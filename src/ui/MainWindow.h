// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "Worker.h"
#include "ImageView.h"
#include <QMainWindow>
#include <QThread>
#include <QTimer>
#include <QSettings>
#include <QElapsedTimer>
#include <QPointer>
#include <array>
class QDialog; class QCheckBox; class QShortcut; class QAction; class QSplitter; class QSpinBox; class QComboBox; class QLineEdit; class QPushButton; class QLabel; class QWidget;
namespace book {
class ActivitySpinner;
/**
 * @brief Coordinates one scanning session and displays its current platen or page.
 *
 * GUI-thread controller: owns widgets, persistent settings and the operation
 * state machine. Worker owns SANE and the eligible file record. Blocking scan
 * and file mutations are queued to its thread; only arm/cancel/progress acknowledgment are direct calls.
 * A pending unsaved page must be saved or explicitly discarded before reuse
 * of the scanner or shutdown. No operation queue; Settings can request a
 * single preview when no real platen preview is displayed.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    /// Show the black platen, optionally restore the last page, and discover the scanner asynchronously.
    explicit MainWindow(StandbyTiming timing = {});
    ~MainWindow() override;
signals:
    /// Request process exit after the worker has closed SANE; zero on normal shutdown.
    void exitRequested(int exitCode);
protected:
    /// Defer closing until outstanding work and worker shutdown have completed.
    void closeEvent(QCloseEvent* event) override;
private:
    /**
     * @brief Exclusive operation state, owned by the GUI thread.
     *
     * Restoring loads one recorded image at startup before scanner discovery;
     * Ready also permits offline editing before the first SANE session.
     * Missing scanner retries discovery; genuine opening failures enter Stopping.
     * Ready -> Scanning (includes destination preparation) -> Returning for a
     * preview, or Saving for a final page. All acquisitions enter Returning until
     * backend activity clears; a status read failure -> Stopping.
     * Saving -> Returning on commit, or SaveFailed until retry/discard.
     * Successful return keeps the spinner and the committed image navigable.
     * Ready -> Removing/Rotating -> Ready. Only Ready accepts scan commands
     * and panel events, and neither does so during a dialog or shutdown.
     * Closing is orthogonal: defer until Ready/Stopping, then shut down.
     */
    enum class State { Stopping, Restoring, Ready, Scanning, Returning, Saving, SaveFailed, Removing, Rotating };
    void buildUi();
    /// Install the fixed toolbar after constructing the image view.
    void buildToolbar();
    /// Show project information offline, interlocking scan and panel commands.
    void showAbout();
    /// Restore and sanitize persisted settings without acquiring an image.
    void restoreSettings();
    /// Apply the initial portrait layout or widen a legacy window once; skip maximized/fullscreen.
    void compactInitialLayout();
    /// Require scanner availability; acquire a preview if needed before opening Settings.
    void requestPreferences();
    /// Track the Settings dialog before constructing its content; apply only on acceptance.
    void showPreferences();
    /// Edit only the current file encoder settings, without acquiring a preview.
    void showFormatSettings();
    /// Update the name label and rotation choices for the numbering policy.
    void updateNumberingControls();
    /// Set display bounds and constrain the stored crop; actual SANE bounds replace nominal ones.
    void setPlatenBounds(QRectF bounds);
    /// Render a black platen or the corrected real preview with the current crop.
    void showPlaten();
    /**
     * @brief Queue an explicit rotation of the eligible last page.
     * @param degrees -90 (left) or 90 (right) from the toolbar; the rotation
     *        worker also accepts 180.
     * Requires Ready and last-page view; preserves file number and scan policy.
     */
    void rotateLast(int degrees);
    /// Replace displayed pixels only after successful file replacement.
    void onRotated(QImage image, QString error);
    /// Refresh displayed metadata from cached pixels and the saved file size.
    void updatePageInfo(const QString& path);
    /// Persist current non-crop settings, coalescing pending text changes.
    void remember();
    /// Persist physical selection after a completed edit, reset or shutdown.
    void rememberCrop();
    /// Derive command availability from state, scanner presence, dialog, shutdown and page eligibility.
    void updateControls();
    /// Show live selection dimensions in the footer of the platen view.
    void updateCropInfo();
    /**
     * @brief Service cancellation, backend activity or physical button polling.
     *
     * Runs approximately every 220 ms on the GUI thread. Queue at most one
     * poll; repeat cancellation while awaiting acquisition completion. Never
     * poll panel events in Returning, during a dialog or outside Ready.
     * Presence and standby policy are independent of image/file controls.
     */
    void tick();
    /**
     * @brief Snapshot settings and queue one acquisition from Ready.
     * @param mode Requested final-page mode.
     * @param preview True for full-platen color preview at 100 dpi, without saving.
     * Ignore requests while busy, closing or in a dialog; validate final DPI.
     */
    void startScan(Mode mode, bool preview=false);
    /**
     * @brief Handle the worker acquisition result on the GUI thread.
     * @param image Complete acquired pixels, null on failure.
     * @param error Nonempty failure details from the worker.
     * @param cancelled True for SANE cancellation.
     * Cancel/failure enters Returning; success displays a full-area preview or saves the
     * final page before waiting for backend release.
     */
    void onAcquired(QImage image, QString error, bool cancelled);
    /// Queue publication or retry of the same pending image, path and encoding.
    void savePending();
    /// Keep commands disabled and the spinner active until backend release.
    void waitForRelease(bool interrupted);
    /// Commit display/eligibility on success; otherwise keep pending pixels for retry/discard.
    void onSaved(QString error, bool overwrite);
    /// Queue deletion of the sole eligible saved or restored page, without confirmation.
    void deleteLast();
    /// Clear the displayed page only after successful removal.
    void onRemoved(QString error);
    /// Display the last saved page (possibly empty) or a pending page after save failure.
    void showPage();
    void activity(QString text);
    /// Open one asynchronous modal warning; ignore additional warnings while a dialog is open.
    void showError(const QString& text);
    void chooseFolder();
    /// Interlock commands, invalidate in-flight panel events and track the dialog for shutdown.
    void beginDialog(QDialog* dialog);
    /// Release the dialog interlock before committing accepted edits or servicing shutdown.
    void endDialog();
    /**
     * @brief Invalidate the eligible last-page target when the output sequence changes.
     * @param persist True to persist settings now; false to coalesce text edits.
     * The cached display may remain, but deletion and rotation are no longer allowed.
     */
    void outputChanged(bool persist = true);
    /// Refresh controls and service a deferred close without abandoning unsaved data.
    void finishOrClose();
    QSettings settings_;
    QThread thread_;
    Worker* worker_; ///< Thread-affine object; deleted via QThread::finished.
    QTimer timer_;
    State state_=State::Ready;
    int exitCode_=0; ///< Nonzero for terminal startup or activity-status failures.
    bool pollPending_=false; ///< At most one queued button or busy-status poll.
    bool scannerAvailable_=false; ///< Independent of image/file operations.
    bool sessionOpened_=false; ///< First SANE opening succeeded; use attachment polling thereafter.
    QString openingError_; ///< Defer a terminal opening error until any offline dialog closes.
    QElapsedTimer startupRetry_;
    bool settingsAfterPreview_=false; ///< Open Settings once the automatic preview settles.
    bool previewRequest_=false; ///< True for the current acquisition request.
    bool platenDisplayed_=false; ///< Last committed view is a selectable platen, synthetic or acquired.
    QString previousInfo_; ///< Restore metadata if an operation is interrupted or fails.
    bool cancelRequested_=false; ///< Repeated until the acquisition result arrives.
    bool closing_=false; ///< Deferred close request; never abandons an unsaved page.
    bool explicitClose_=false; ///< User or signal requested exit, rather than terminal error acknowledgment.
    bool modalOpen_=false; ///< Interlock for active dialogs and deferred Settings opening.
    QPointer<QDialog> activeDialog_; ///< Null during the queued Settings reservation.
    bool panelPollPending_=false; ///< The outstanding idle poll includes panel sensors.
    bool discardPanelResult_=false; ///< A dialog overlapped the outstanding sensor poll.
    bool panelContinuityLost_=false; ///< Require the backend stale-event drain before listening again.
    QElapsedTimer lastPanelPoll_; ///< Completion of the most recent requested sensor poll.
    QString lastPollError_; ///< Most recent polling error, logged once per episode.
    bool pollErrorShown_=false; ///< Acknowledgment was requested for this episode.
    bool applyingSettings_=false, shutdownStarted_=false, shutdownComplete_=false;
    QRectF bounds_, crop_; ///< Physical platen and selection in millimeters.
    QImage page_, pending_; ///< Last saved page and unsaved acquisition; ImageView owns displayed pixels.
    QString displayedPagePath_; ///< Display metadata only; Worker owns the deletion target.
    bool lastPageEligible_ = false; ///< GUI eligibility only; worker owns the target path.
    bool interruptedReturn_=false; ///< Interrupted returns retain the navigation interlock.
    QString returnError_; ///< Defer acquisition error until backend activity clears.
    QTimer settingsTimer_; ///< Single-shot 500 ms debounce for text settings.
    QString pendingPath_, pendingFormat_, pageInfo_; ///< Frozen pending destination/encoder; display text.
    int pendingTiffCompression_=1;
    bool pendingOverwrite_=false; ///< Approval frozen for this acquisition and its retries.
    int pendingQuality_=95; ///< JPEG quality snapshot retained for save retry.
    ImageView* view_;
    QWidget* scanSettings_; QWidget* outputSettings_;
    std::array<QAction*,4> navigationActions_{};
    std::array<QComboBox*,3> dpi_{};
    std::array<int,3> dpiValues_{300,300,300};
    int threshold_=129, quality_=95, tiffCompression_=1;
    bool adaptiveThreshold_=true; ///< Saved preference, retained with older backends.
    bool adaptiveSupported_=false; ///< Capability reported by the worker at opening.
    std::array<ToneSettings,2> tones_{}; ///< Independent Color and Gray adjustments.
    QImage rawPreview_; ///< Real, immutable 100-dpi Color source; null for synthetic platen.
    ActivitySpinner* spinner_;
    QString activityText_; ///< Current operation name, used for row-progress text.
    QSplitter* splitter_;
    QAction* settingsAction_;
    QAction* aboutAction_;
    QAction* deleteAction_;
    QAction* previewAction_;
    QAction* fullAreaAction_; ///< Platen-only context action; does not acquire pixels.
    std::array<QAction*,2> rotationActions_{};
    QLineEdit *folder_, *prefix_;
    QLabel* prefixLabel_;
    QCheckBox* numbering_;
    QPushButton* formatSettings_;
    QComboBox *format_, *rotation_;
    QPushButton *cancel_, *retry_, *discard_;
    QShortcut* cancelShortcut_; ///< Enabled only while an acquisition can be cancelled.
    std::array<QAction*,3> scanActions_{};
    QLabel *info_;
    QLabel *scannerStatus_;
};
}
