/** @file
 * @brief Worker-thread operations and error translation for the GUI.
 */
#include "Worker.h"
#include <QFile>
#include <QElapsedTimer>
#include <QTransform>
#include <algorithm>
#include "ScanPreview.h"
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
void Worker::pollBusy() {
    try { emit busyPolled(scanner_.busy(), {}); }
    catch (const ScanError& e) { emit busyPolled(false, scanError(e)); }
    catch (const std::exception& e) { emit busyPolled(false, QString::fromUtf8(e.what())); }
}
void Worker::shutdown() { scanner_.close(); emit shutDown(); }
void Worker::openScanner() {
    try { scanner_.open(); const auto b=scanner_.platen(); emit opened(QRectF(QPointF(b.left,b.top),QPointF(b.right,b.bottom)), {}); }
    catch (const ScanError& e) { scanner_.close(); emit opened({}, scanError(e)); }
    catch (const std::exception& e) { scanner_.close(); emit opened({}, QString::fromUtf8(e.what())); }
}
void Worker::pollButtons() {
    try { emit polled(int(scanner_.poll()), {}); }
    catch (const ScanError& e) { emit polled(0, scanError(e)); }
    catch (const std::exception& e) { emit polled(0,QString::fromUtf8(e.what())); }
}
void Worker::scan(Request request, Rotation rotation, OutputSettings output) {
    try {
        PageDestination destination{};
        // Resolve the number once before acquisition. Orientation parity and
        // retry destination must use that same number, not a later directory scan.
        if (!request.preview) {
            destination = preparePage(output);
            emit destinationPrepared(destination.path);
        }
        ScanPreview preview;
        QElapsedTimer refresh;
        const int degrees = request.preview ? 0 : rotationDegrees(rotation, destination.number);
        auto image = toImage(scanner_.acquire(request, [&](const Frame& frame, int rows) {
            preview.append(frame, rows);
            if (preview.image().isNull() || rows < std::min(8,frame.height) ||
                (refresh.isValid() && refresh.elapsed() < 100)) return;
            // Never queue an unbounded number of images or wait for the GUI.
            if (progressPending_.exchange(true)) return;
            refresh.start();
            QImage snapshot = degrees ? preview.image().transformed(QTransform().rotate(degrees)) : preview.image();
            emit scanProgress(std::move(snapshot), std::min(99, rows*100/frame.height));
        }));
        if (!request.preview) rotatePage(image, rotation, destination.number);
        emit acquired(std::move(image),{},false);
    } catch (const ScanError& e) { emit acquired({},scanError(e),e.status()==SANE_STATUS_CANCELLED); }
    catch (const std::exception& e) { emit acquired({},QString::fromUtf8(e.what()),false); }
}
void Worker::save(QImage image, QString path, QString format, int quality) {
    try {
        const bool directorySynced = savePage(image, path, format, quality);
        // A failed directory sync is post-commit, so keep the new target and
        // warn rather than making the GUI retry an already published page.
        lastPage_ = LastPage{path, format, quality};
        if (!directorySynced)
            emit publicationWarning(tr("Page saved, but the directory could not be synchronized. Check the storage before continuing."));
        emit saved({});
    } catch (const std::exception& e) { emit saved(QString::fromUtf8(e.what())); }
}
void Worker::remove() {
    try {
        if (!lastPage_) throw std::runtime_error("No eligible saved page");
        removePage(lastPage_->path);
        lastPage_.reset();
        emit removed({});
    } catch (const std::exception& e) { emit removed(QString::fromUtf8(e.what())); }
}
void Worker::rotateSaved(QImage image, int degrees) {
    try {
        if (!lastPage_ || image.isNull()) throw std::runtime_error("No eligible saved page");
        // Rotate the in-memory acquisition, not the decoded JPEG on disk.
        if (degrees == 180) rotate180(image);
        else rotatePage(image, degrees == 90 ? Rotation::Right : Rotation::Left, 1);
        auto& page = *lastPage_;
        if (!replacePage(image, page.path, page.format, page.quality))
            emit publicationWarning(tr("Page rotated, but the directory could not be synchronized. Check the storage before continuing."));
        emit rotated(std::move(image), {});
    } catch (const std::exception& e) { emit rotated({}, QString::fromUtf8(e.what())); }
}
}
