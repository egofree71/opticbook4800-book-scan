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
    enum class State { Disconnected, Connecting, Ready, Scanning, Saving, SaveFailed, Removing, Rotating };
    void buildUi();
    void restoreSettings();
    void compactInitialLayout();
    void showPreferences();
    void rotateLast(int degrees);
    void onRotated(QImage image, QString error);
    void updatePageInfo(const QString& path);
    void remember();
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
    void outputChanged();
    void finishOrClose();
    QSettings settings_;
    QThread thread_;
    Worker* worker_;
    QTimer timer_;
    State state_=State::Disconnected;
    bool pollPending_=false, previewRequest_=false, cancelRequested_=false, closing_=false;
    bool modalOpen_=false;
    QString lastPollError_;
    bool restoring_=false, shutdownStarted_=false, shutdownComplete_=false;
    QRectF bounds_, crop_;
    QImage preview_, page_, pending_;
    PageSequence sequence_;
    QString pendingPath_, pendingFormat_, pageInfo_;
    int pendingNumber_=0, pendingQuality_=95;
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
