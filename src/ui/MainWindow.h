#pragma once
#include "Worker.h"
#include "ImageView.h"
#include <QMainWindow>
#include <QThread>
#include <QTimer>
#include <QSettings>
#include <array>
class QSplitter; class QSpinBox; class QComboBox; class QLineEdit; class QPushButton; class QLabel; class QWidget;
namespace book {
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    // Only Ready accepts new acquisitions or physical panel events. Scanning
    // includes preparation; Returning waits for the cancelled/failed worker
    // to release its resources. Saving must commit or enter SaveFailed, where
    // retry/discard is required before any new scan or shutdown.
    enum class State { Disconnected, Connecting, Ready, Scanning, Returning, Saving, SaveFailed, Removing, Rotating };
    void buildUi();
    void restoreSettings();
    void compactInitialLayout();
    void showPreferences();
    void rotateLast(int degrees);
    void onRotated(QImage image, QString error);
    void updatePageInfo(const QString& path);
    void remember();
    void rememberCrop();
    void updateControls();
    void updateCropLabel();
    void connectScanner();
    void tick();
    void startScan(Mode mode, bool preview=false);
    void onAcquired(QImage image, QString error, bool cancelled);
    void savePending();
    void onSaved(QString error);
    void deleteLast();
    void onRemoved(QString error);
    void showPreview();
    void showPage();
    void activity(QString text);
    void showError(const QString& text);
    void chooseFolder();
    void outputChanged(bool persist = true);
    void finishOrClose();
    QSettings settings_;
    QThread thread_;
    Worker* worker_;
    QTimer timer_;
    State state_=State::Disconnected;
    bool pollPending_=false; ///< At most one queued button or busy-status poll.
    bool previewRequest_=false;
    bool cancelRequested_=false; ///< Repeated until the acquisition result arrives.
    bool closing_=false; ///< Deferred close request; never abandons an unsaved page.
    bool modalOpen_=false;
    QString lastPollError_;
    bool restoring_=false, shutdownStarted_=false, shutdownComplete_=false;
    QRectF bounds_, crop_;
    QImage preview_, page_, pending_;
    QString displayedPagePath_; ///< Display metadata only; Worker owns the deletion target.
    bool lastPageEligible_ = false;
    QString returnError_;
    QTimer settingsTimer_;
    QString pendingPath_, pendingFormat_, pageInfo_;
    int pendingQuality_=95;
    ImageView* view_;
    QWidget* scanSettings_; QWidget* outputSettings_;
    std::array<QComboBox*,3> dpi_{};
    std::array<int,3> dpiValues_{300,300,300};
    int threshold_=128, digits_=4, quality_=95;
    QWidget* activityPanel_;
    QLabel* activityLabel_;
    QSplitter* splitter_;
    QPushButton* preferences_;
    std::array<QPushButton*,3> manualRotation_{};
    QLineEdit *folder_, *prefix_;
    QComboBox *format_, *rotation_;
    QPushButton *connect_, *previewButton_, *previewView_, *pageView_, *cancel_, *remove_, *retry_, *discard_, *resetCrop_;
    std::array<QPushButton*,3> scanButtons_{};
    QLabel *cropLabel_, *info_;
};
}
