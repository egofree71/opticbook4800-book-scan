// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Worker-thread operations and error translation for the GUI.
 */
#include "Worker.h"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <cmath>
#include <QElapsedTimer>
#include <QDebug>
#include <QTransform>
#include <algorithm>
#include "LiveImage.h"
namespace book {
namespace {
QString scanError(const ScanError& error) {
    QString message = QString::fromUtf8(error.what());
    switch (error.status()) {
    // SANE does not distinguish an unpowered scanner from an uncertain
    // hardware state here. Include both recovery and stop/power-off guidance.
    case SANE_STATUS_IO_ERROR:
        message += QObject::tr("\n\nCheck that the scanner is powered on and connected. "
            "If the carriage stopped unexpectedly, anything is still moving or the lamp remains on, "
            "switch off the scanner immediately. Do not push the carriage by hand or retry a failed powered recovery. Consult /var/lib/opticbook4800/logs/scanner.log before scanning again.");
        break;
    case SANE_STATUS_ACCESS_DENIED:
        message += QObject::tr("\n\nCheck membership of the opticbook4800 group and sign in again.");
        break;
    case SANE_STATUS_DEVICE_BUSY:
        message += QObject::tr("\n\nWait for the scanner to finish or close another scanning application.");
        break;
    case SANE_STATUS_NO_MEM:
        message += QObject::tr("\n\nTry a lower resolution.");
        break;
    default: break;
    }
    return message;
}
}
void Worker::finishRest() {
    if (!awaitingRest_) return;
    // A cancelled/refused request before sane_start() succeeds has no new
    // worker outcome. Do not repeat a previous cycle's warning or reset its
    // standby refusal.
    if (!scanner_.lastRequestStarted()) {
        awaitingRest_ = false;
        return;
    }
    cycleFailed_ = scanner_.lastCycleFailed();
    const auto now = std::chrono::steady_clock::now();
    standby_.rested(now);
    standbyNotice_.clear();
    if (cycleFailed_) {
        standby_.failed(false, now);
        standbyNotice_ = tr("Scanner cycle ended with an error. See scanner log.");
    }
    awaitingRest_ = false;
}
void Worker::pollBusy() {
    try {
        const bool busy = scanner_.busy();
        if (!busy) finishRest();
        const auto warning = !busy && cycleFailed_
            ? scanError(ScanError(tr("Scanner cycle ended with an error").toStdString(), SANE_STATUS_IO_ERROR))
            : QString();
        emit busyPolled(busy, {}, warning);
    }
    catch (const ScanError& e) { emit busyPolled(false, scanError(e), {}); }
    catch (const std::exception& e) { emit busyPolled(false, QString::fromUtf8(e.what()), {}); }
}
void Worker::shutdown(bool safeToArm) {
    try {
        if (safeToArm && standbySupported_ && scanner_.isOpen() && !scanner_.busy()) {
            standby_.observe(scanner_.connection(), std::chrono::steady_clock::now());
            const auto action = standby_.closing();
            if (action != StandbyPolicy::Action::None)
                scanner_.setStandby(true);
        }
    } catch (const std::exception& e) {
        qWarning() << "Standby on close:" << e.what();
    }
    scanner_.close();
    emit shutDown();
}
void Worker::disarmOnAttachment() {
    if (!standbySupported_) return;
    try {
        scanner_.setStandby(false);
    } catch (const std::exception& e) {
        qWarning() << "Standby on attachment:" << e.what();
        standbyNotice_ = tr("Automatic standby may still be armed. See scanner log.");
    }
}
void Worker::openScanner() {
    try {
        scanner_.open();
        const auto b = scanner_.platen();
        standbySupported_ = scanner_.supportsStandby();
        const auto connection = scanner_.connection();
        if (!connection) throw ScannerNotFound();
        disarmOnAttachment();
        standby_.observe(connection, std::chrono::steady_clock::now());
        emit opened(QRectF(QPointF(b.left,b.top),QPointF(b.right,b.bottom)),
                    scanner_.supportsAdaptiveThreshold(), {});
    }
    catch (const ScannerNotFound&) { scanner_.close(); emit waitingForScanner(); }
    catch (const ScanError& e) { scanner_.close(); emit opened({}, false, scanError(e)); }
    catch (const std::exception& e) { scanner_.close(); emit opened({}, false, QString::fromUtf8(e.what())); }
}
void Worker::pollIdle(bool listen) {
    auto availability = Availability::Unknown;
    try {
        const auto now = std::chrono::steady_clock::now();
        if (awaitingRest_) {
            if (scanner_.busy()) {
                emit polled(int(Button::None), int(Availability::Present), {}, standbyNotice_);
                return;
            }
            finishRest();
        }
        const bool changed = standby_.observe(scanner_.connection(), now);
        if (changed) {
            standbyNotice_.clear();
            if (standby_.available()) disarmOnAttachment();
        }
        if (!standby_.available()) {
            availability = standby_.armed() ? Availability::PossibleStandby : Availability::Missing;
            emit polled(int(Button::None), int(availability), {}, {});
            return;
        }
        availability = Availability::Present;
        if (standbySupported_) {
            const auto action = standby_.next(now);
            if (action != StandbyPolicy::Action::None) {
                try {
                    scanner_.setStandby(true);
                    standby_.confirmed();
                    standbyNotice_.clear();
                } catch (const ScanError& e) {
                    qWarning() << "Standby:" << e.what();
                    const bool retry = standby_.failed(e.status() == SANE_STATUS_DEVICE_BUSY,
                                                       std::chrono::steady_clock::now());
                    if (retry)
                        standbyNotice_ = tr("Standby timer busy; retry pending.");
                    else if (e.status() == SANE_STATUS_UNSUPPORTED)
                        standbyNotice_ = tr("Automatic standby will be available after the next scan.");
                    else
                        standbyNotice_ = tr("Automatic standby not armed. See scanner log.");
                } catch (const std::exception& e) {
                    qWarning() << "Standby:" << e.what();
                    standby_.failed(false, std::chrono::steady_clock::now());
                    standbyNotice_ = tr("Automatic standby not armed. See scanner log.");
                }
            }
        }
        const auto button = listen ? scanner_.poll() : Button::None;
        emit polled(int(button), int(availability), {}, standbyNotice_);
    } catch (const ScanError& e) { emit polled(int(Button::None), int(availability), scanError(e), standbyNotice_); }
    catch (const std::exception& e) { emit polled(int(Button::None), int(availability), QString::fromUtf8(e.what()), standbyNotice_); }
}
void Worker::restorePage(QVariantMap record) {
    QImage image;
    const auto path=record.value("path").toString();
    const auto format=record.value("format").toString();
    const auto crop=record.value("crop").toRectF();
    // Migrate obsolete fields only once, after a successful decode.
    const auto removedFields = record.remove("identity") + record.remove("quality") +
                               record.remove("compression");
    try {
        if (QDir::isAbsolutePath(path) && QFileInfo(path).absolutePath()==record.value("folder").toString() &&
            (format=="png" || format=="jpg" || format=="tif") &&
            QFileInfo(path).suffix()==format &&
            QFileInfo(path).completeBaseName().startsWith(record.value("prefix").toString()) &&
            std::isfinite(crop.left()) && std::isfinite(crop.top()) &&
            std::isfinite(crop.right()) && std::isfinite(crop.bottom()) &&
            std::isfinite(crop.width()) && std::isfinite(crop.height()) &&
            crop.width()>=MinimumScanExtentMm-1e-9 && crop.height()>=MinimumScanExtentMm-1e-9) {
            image=loadSavedPage(path,format);
            if (!image.isNull()) {
                lastPage_=LastPage{path,format};
                if (removedFields != 0) emit resumeRecordChanged(record);
            } else if (QFileInfo::exists(path)) {
                qWarning() << "Cannot restore saved page:" << path;
            }
        }
    } catch (const std::exception& e) {
        qWarning() << "Cannot restore saved page:" << path << e.what();
        image={};
    }
    emit restored(std::move(image),path,crop);
}
void Worker::scan(Request request, Rotation rotation, OutputSettings output, ToneSettings tone) {
    cycleFailed_ = false;
    try {
        PageDestination destination{};
        // Resolve the number once before acquisition. Orientation parity and
        // retry destination must use that same number, not a later directory scan.
        if (!request.preview) {
            destination = preparePage(output);
            emit destinationPrepared(destination.path);
        }
        LiveImage live;
        QElapsedTimer refresh;
        const int degrees = request.preview ? 0 : rotationDegrees(rotation, destination.number);
        const ToneCurve curve(tone, request.mode==Mode::Color);
        awaitingRest_ = true;
        auto image = toImage(scanner_.acquire(request, [&](Frame& frame, int rows) {
            if (!request.preview && request.mode!=Mode::Binary)
                curve.applyRow(frame.pixels.data()+size_t(rows-1)*frame.stride, frame.width);
            publishProgress(live, refresh, frame, rows, degrees, request.preview ? &curve : nullptr);
        }));
        rotateImage(image, degrees);
        if (!request.preview) {
            acquiredOutput_=output;
            // Keep the accepted physical request, before any image rotation.
            // Scanner reapplies the same SANE_FIX conversion on the next scan
            // and rejects backend-adjusted geometry.
            acquiredCrop_=QRectF(QPointF(request.area.left,request.area.top),
                                 QPointF(request.area.right,request.area.bottom));
        }
        emit acquired(std::move(image),{},false);
    } catch (const ScanError& e) { emit acquired({},scanError(e),e.status()==SANE_STATUS_CANCELLED); }
    catch (const std::exception& e) { emit acquired({},QString::fromUtf8(e.what()),false); }
}
void Worker::publishProgress(LiveImage& live, QElapsedTimer& refresh,
                             const Frame& frame, int rows, int degrees, const ToneCurve* previewCurve) {
    // Correct only display samples for previews; Settings needs the raw frame.
    live.append(frame, rows, previewCurve);
    if (live.image().isNull() || rows < std::min(8, frame.height) ||
        (refresh.isValid() && refresh.elapsed() < 100)) return;
    // Never queue an unbounded number of images or wait for the GUI.
    if (progressPending_.exchange(true)) return;
    refresh.start();
    QImage snapshot = degrees ? live.image().transformed(QTransform().rotate(degrees)) : live.image();
    emit scanProgress(std::move(snapshot), std::min(99, rows * 100 / frame.height));
}
void Worker::save(QImage image, QString path, QString format, int quality, int tiffCompression, bool overwrite) {
    try {
        const bool directorySynced = overwrite
            ? replacePage(image, path, format, quality, tiffCompression)
            : savePage(image, path, format, quality, tiffCompression);
        // A failed directory sync is post-commit, so keep the new target and
        // warn rather than making the GUI retry an already published page.
        const auto absolutePath=QDir::cleanPath(QFileInfo(path).absoluteFilePath());
        QVariantMap record{{"path",absolutePath},{"folder",QFileInfo(absolutePath).absolutePath()},
            {"prefix",acquiredOutput_.prefix},{"format",format},{"crop",acquiredCrop_}};
        lastPage_ = LastPage{absolutePath, format};
        emit resumeRecordChanged(record);
        if (!directorySynced)
            emit publicationWarning(tr("Page saved, but the directory could not be synchronized. Check the storage before continuing."));
        emit saved({}, overwrite);
    } catch (const MissingPage&) {
        // A missing approved target revokes replacement approval permanently
        // for this acquisition, even if another file later appears at the path.
        emit saved(tr("Approved destination no longer exists. Retry to save without replacing any file."), false);
    } catch (const std::exception& e) { emit saved(QString::fromUtf8(e.what()), overwrite); }
}
void Worker::remove() {
    try {
        if (!lastPage_) throw std::runtime_error("No eligible saved page");
        removePage(lastPage_->path);
        lastPage_.reset();
        emit resumeRecordChanged({});
        emit removed({});
    } catch (const std::exception& e) { emit removed(QString::fromUtf8(e.what())); }
}
void Worker::rotateSaved(QImage image, int degrees, int quality, int tiffCompression) {
    try {
        if (!lastPage_ || image.isNull()) throw std::runtime_error("No eligible saved page");
        auto& page = *lastPage_;
        // Use cached pixels; for a restored page these are the single decoded
        // disk image, retained across subsequent manual rotations.
        rotateImage(image, degrees);
        const bool synced=replacePage(image, page.path, page.format, quality, tiffCompression);
        if (!synced)
            emit publicationWarning(tr("Page rotated, but the directory could not be synchronized. Check the storage before continuing."));
        emit rotated(std::move(image), {});
    } catch (const std::exception& e) { emit rotated({}, QString::fromUtf8(e.what())); }
}
}
