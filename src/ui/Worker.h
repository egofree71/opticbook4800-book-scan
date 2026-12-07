// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "Page.h"
#include "Tone.h"
#include <QObject>
#include <QRectF>
#include <QVariantMap>
#include <optional>
#include <atomic>
#include <QElapsedTimer>
#include "LiveImage.h"
#include "StandbyPolicy.h"

namespace book {
/**
 * @brief Executes serialized scanner and file operations outside the GUI thread.
 *
 * Owns the SANE session and the sole eligible last-page file record. The GUI
 * queues operations one at a time and handles the result signals; only arm(),
 * cancel() and acknowledgeProgress() may be called directly from another thread.
 */
class Worker : public QObject {
    Q_OBJECT
public:
    explicit Worker(StandbyTiming timing = {}) : standby_(timing) {}
    /// Open the backend and report platen bounds; close any incomplete session on failure.
    void openScanner();
    /// Restore only the recorded page, without scanner access or directory discovery.
    void restorePage(QVariantMap record);
    /// Close SANE on its owner thread, then signal that the thread can quit.
    void shutdown(bool safeToArm);
    enum class Availability { Present, Missing, PossibleStandby, Unknown };
    /// Observe attachment, apply the idle policy, and optionally consume a panel event.
    void pollIdle(bool listen);
    /// Query backend activity after an acquisition; not a hardware health check.
    void pollBusy();
    /** Invalidate the only eligible deletion/rotation target, without changing the persisted last save. */
    void forgetLastPage() { lastPage_.reset(); }
    /**
     * @brief Prepare a destination, acquire and orient one image without saving.
     * @param request Acquisition settings; preview skips naming and rotation.
     * @param rotation Automatic orientation policy, using the prepared number.
     * @param output Snapshot of output settings for the request.
     * @param tone Snapshot of tonal settings, ignored for preview and binary.
     * @pre arm() has been called before queuing this operation.
     */
    void scan(Request request, Rotation rotation, OutputSettings output, ToneSettings tone);
    /**
     * @brief Publish a complete image, replacing a literal destination only with explicit approval.
     * @param image Acquired and oriented pixels.
     * @param path Previously prepared destination, unchanged on retry.
     * @param format Encoder name (png, jpg or tif).
     * @param quality JPEG quality, 1–100.
     * @param tiffCompression TIFF compression for the prepared save.
     * @param overwrite Explicit approval for the prepared literal path.
     * Failed publication keeps the preceding eligible target. A missing
     * approved target revokes overwrite approval in the result signal.
     */
    void save(QImage image, QString path, QString format, int quality, int tiffCompression, bool overwrite);
    /** Remove the last eligible published page by its recorded path. */
    void remove();
    /**
     * @brief Atomically update the eligible file from the cached image.
     * @param image Current cached pixels (decoded once at startup for restored pages).
     * @param degrees Supported values: -90 (left), 90 (right), 180.
     * @param quality Current JPEG quality.
     * @param tiffCompression Current TIFF compression.
     * Original path, encoder and page number are unchanged.
     */
    void rotateSaved(QImage image, int degrees, int quality, int tiffCompression);
    /// Direct cross-thread call before queueing a new acquisition.
    void arm() noexcept { scanner_.arm(); }
    /// GUI acknowledges the queued snapshot, allowing the next one to be published.
    void acknowledgeProgress() noexcept { progressPending_.store(false); }
    /// Direct cross-thread cancellation; cannot wait for the worker event loop.
    void cancel() noexcept { scanner_.requestCancel(); }
signals:
    /// SANE handle and session have been released.
    void shutDown();
    /// Platen bounds and optional driver capabilities on success; nonempty error on failure.
    void opened(QRectF bounds, bool adaptiveSupported, QString error);
    void waitingForScanner();
    /// Null image on failure; crop is the recorded physical rectangle in millimeters.
    void restored(QImage image, QString path, QRectF crop);
    /// Single persistent record after save, deletion or successful legacy restoration.
    void resumeRecordChanged(QVariantMap record);
    /// Button and attachment availability encoded as ints; no event on error.
    void polled(int button, int availability, QString error, QString standbyNotice);
    /// Software activity and optional completed-cycle warning, separate from poll failure.
    void busyPolled(bool busy, QString error, QString cycleWarning);
    /// Final-scan path resolved before acquisition; not a filesystem reservation.
    void destinationPrepared(QString path);
    /// Immutable bounded display snapshot, oriented like the final page; percent is 0–99.
    void scanProgress(QImage image, int percent);
    /// Complete image on success; null image on failure; cancelled marks SANE cancellation.
    void acquired(QImage image, QString error, bool cancelled);
    /// Nonempty error means publication failed; overwrite is the remaining approval for a retry.
    void saved(QString error, bool overwrite);
    /// Publication succeeded but directory synchronization failed; do not retry.
    void publicationWarning(QString message);
    /// Nonempty error means the eligible target could not be removed.
    void removed(QString error);
    /// New cached orientation on success; null image and error on failure.
    void rotated(QImage image, QString error);
private:
    /// Record the completed worker outcome and reset the idle policy.
    void finishRest();
    /// Best-effort cancellation of a previous firmware countdown on attachment.
    void disarmOnAttachment();
    /// Sample complete rows and publish at most one snapshot every 100 ms.
    void publishProgress(LiveImage& live, QElapsedTimer& refresh,
                         const Frame& frame, int rows, int degrees, const ToneCurve* previewCurve);
    Scanner scanner_;
    StandbyPolicy standby_;
    QString standbyNotice_; ///< Nonmodal, retained until release or attachment change.
    bool standbySupported_ = false;
    bool awaitingRest_ = false;
    bool cycleFailed_ = false;
    std::atomic<bool> progressPending_{false}; ///< At most one queued display snapshot.
    struct LastPage {
        QString path, format;
    };
    OutputSettings acquiredOutput_;
    QRectF acquiredCrop_; ///< Accepted acquisition rectangle, in millimeters.
    std::optional<LastPage> lastPage_; ///< Only target of explicit removal or replacement.
};
}
