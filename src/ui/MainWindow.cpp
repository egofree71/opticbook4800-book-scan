/** @file
 * @brief Book scanning controls, settings and coordination of one page at a time.
 */
#include "MainWindow.h"
#include <QCloseEvent>
#include <QButtonGroup>
#include <QIntValidator>
#include <QLocale>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QScreen>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QMessageBox>
#include <QProgressBar>
#include <QGridLayout>
#include <QFrame>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace book {
namespace {
QSpinBox* spin(int min,int max,int value,QWidget* parent) {
    auto* box=new QSpinBox(parent);
    box->setRange(min,max);
    box->setValue(value);
    return box;
}
QString modeText(Mode mode) {
    switch(mode) {
        case Mode::Color: return QObject::tr("Color");
        case Mode::Gray: return QObject::tr("Grayscale");
        case Mode::Binary: return QObject::tr("Black and white");
    }
    return {};
}
}
MainWindow::MainWindow(): worker_(new Worker) {
    settingsTimer_.setSingleShot(true);
    settingsTimer_.setInterval(500);
    connect(&settingsTimer_, &QTimer::timeout, this, &MainWindow::remember);
    buildUi();
    restoreSettings();
    // Restore widgets before starting the worker. Thereafter queued
    // operations serialize scanner and file work outside the GUI thread.
    worker_->moveToThread(&thread_);
    connect(&thread_,&QThread::finished,worker_,&QObject::deleteLater);
    connect(worker_,&Worker::opened,this,[this](QRectF bounds,QString error){
        if(error.isEmpty()) {
            bounds_=bounds;
            crop_=crop_.intersected(bounds_);
            if (crop_.width() < 1 - 1e-9 || crop_.height() < 1 - 1e-9) crop_ = bounds_;
            view_->setCrop(crop_);
            state_=State::Ready;
            updateCropLabel();
            rememberCrop();
            remember();
            if (!closing_) {
                show();
                if(settings_.value("portraitLayoutVersion",0).toInt()!=2)
                    QTimer::singleShot(0,this,&MainWindow::compactInitialLayout);
            }
        } else {
            state_=State::Stopping;
            exitCode_=1;
            closing_=true;
            showError(tr("Cannot open OpticBook 4800.\n\n%1\n\n"
                         "Make sure the scanner is powered on and connected and the compatible driver is installed, "
                         "then restart the application.").arg(error));
        }
        finishOrClose();
    });
    // A poll may finish after a GUI action or dialog changed eligibility.
    // Recheck the state when consuming the result, not only when scheduling it.
    connect(worker_,&Worker::polled,this,[this](int button,QString error){
        pollPending_=false;
        if(state_!=State::Ready || closing_ || modalOpen_) return;
        if(!error.isEmpty()) {
            if(error!=lastPollError_) {
                lastPollError_=error;
                showError(error);
            }
            return;
        }
        lastPollError_.clear();
        switch(Button(button)) {
        case Button::Color: startScan(Mode::Color); break;
        case Button::Gray: startScan(Mode::Gray); break;
        case Button::Binary: startScan(Mode::Binary); break;
        case Button::Delete: deleteLast(); break;
        case Button::None: break;
        }
    });
    // Backend worker release is distinct from the acquisition result. Do
    // not resume commands on status-read failure; require a new session.
    connect(worker_, &Worker::busyPolled, this, [this](bool busy, QString error) {
        pollPending_ = false;
        if (state_ != State::Returning) return;
        if (busy && error.isEmpty()) return;
        if (!error.isEmpty()) {
            state_ = State::Stopping;
            exitCode_ = 1;
            closing_ = true;
            const auto details = returnError_.isEmpty() ? error : returnError_ + "\n\n" + error;
            showError(details + tr("\n\nScanner activity could not be verified. The application will close. "
                                   "Restart it when the scanner is safe to use."));
        } else {
            state_ = State::Ready;
            if (!returnError_.isEmpty()) showError(returnError_);
        }
        returnError_.clear();
        finishOrClose();
    });
    // Keep the worker-resolved name for the entire scan/save/retry cycle.
    connect(worker_, &Worker::destinationPrepared, this, [this](QString path) {
        pendingPath_ = std::move(path);
        if (!cancelRequested_) activity(tr("Scanning %1…").arg(QFileInfo(pendingPath_).fileName()));
    });
    connect(worker_, &Worker::scanProgress, this, [this](QImage image, int percent) {
        worker_->acknowledgeProgress();
        if (state_!=State::Scanning || cancelRequested_ || closing_ || image.isNull()) return;
        const bool first=!displayingAcquisition_;
        displayingAcquisition_=true;
        view_->showAcquisition(std::move(image));
        info_->setText(tr("%1  |  %2%").arg(activityLabel_->text(), QString::number(percent)));
        if (first) updateControls();
    });
    connect(worker_,&Worker::acquired,this,&MainWindow::onAcquired);
    connect(worker_,&Worker::saved,this,&MainWindow::onSaved);
    connect(worker_, &Worker::publicationWarning, this, &MainWindow::showError);
    connect(worker_,&Worker::removed,this,&MainWindow::onRemoved);
    connect(worker_,&Worker::rotated,this,&MainWindow::onRotated);
    connect(worker_,&Worker::shutDown,this,[this]{
        shutdownComplete_=true;
        thread_.quit();
        if (isVisible()) close();
        emit exitRequested(exitCode_);
    });
    thread_.start();
    connect(&timer_,&QTimer::timeout,this,&MainWindow::tick);
    timer_.start(220);
    updateControls();
    QMetaObject::invokeMethod(worker_,&Worker::openScanner,Qt::QueuedConnection);
}
MainWindow::~MainWindow() {
    timer_.stop();
    thread_.quit();
    thread_.wait();
}
void MainWindow::buildUi() {
    setWindowTitle(tr("OpticBook 4800 Scanner"));
    resize(850,760);
    auto* splitter=new QSplitter(this);
    splitter_=splitter;
    setCentralWidget(splitter);
    auto* display=new QWidget(splitter);
    auto* left=new QVBoxLayout(display);
    left->setContentsMargins(4,4,4,4);
    auto* panel=new QWidget(splitter);
    auto* right=new QVBoxLayout(panel);
    panel->setMinimumWidth(280);
    auto* viewTools=new QGroupBox(tr("View"),panel);
    auto* viewLayout=new QVBoxLayout(viewTools);
    auto* tools=new QHBoxLayout;
    previewView_=new QPushButton(tr("Crop preview"),display);
    pageView_=new QPushButton(tr("Last page"),display);
    previewView_->setObjectName("cropView");
    pageView_->setObjectName("pageView");
    auto* views=new QButtonGroup(this);
    views->setExclusive(true);
    for(auto* button:{previewView_,pageView_}) {
        button->setCheckable(true);
        views->addButton(button);
    }
    pageView_->setChecked(true);
    previewView_->setToolTip(tr("Return to the cached preview to adjust the scan area (no new scan)"));
    pageView_->setToolTip(tr("Display the latest acquired page (no new scan)"));
    auto* viewButtons=new QHBoxLayout;
    viewButtons->addWidget(previewView_);
    viewButtons->addWidget(pageView_);
    viewLayout->addLayout(viewButtons);
    auto* minus=new QPushButton(tr("−"),display);
    auto* plus=new QPushButton(tr("+"),display);
    auto* fit=new QPushButton(tr("Fit"),display);
    auto* actual=new QPushButton(tr("100%"),display);
    navigation_={minus,plus,fit,actual};
    for(auto* button:navigation_) {
        button->setMinimumWidth(36);
        button->setMaximumWidth(60);
        tools->addWidget(button);
    }
    viewLayout->addLayout(tools);
    view_=new ImageView(display);
    view_->setObjectName("imageView");
    left->addWidget(view_,1);
    // A child overlay leaves the underlying image and its geometry unchanged.
    auto* overlay=new QGridLayout(view_);
    overlay->setContentsMargins(0,0,0,0);
    auto* frame=new QFrame(view_);
    activityPanel_=frame;
    frame->setObjectName("activityPanel");
    frame->setFrameShape(QFrame::StyledPanel);
    frame->setAutoFillBackground(true);
    frame->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* activityLayout=new QVBoxLayout(frame);
    activityLabel_=new QLabel(frame);
    activityLabel_->setObjectName("activityLabel");
    activityLabel_->setAlignment(Qt::AlignCenter);
    activityLabel_->setWordWrap(true);
    auto* progress=new QProgressBar(frame);
    progress->setObjectName("activityProgress");
    progress->setRange(0,0);
    progress->setTextVisible(false);
    progress->setMinimumWidth(170);
    activityLayout->addWidget(activityLabel_);
    activityLayout->addWidget(progress);
    overlay->addWidget(frame,0,0,Qt::AlignCenter);
    frame->hide();
    auto* pageTools=new QHBoxLayout;
    const std::array<int,3> angles{-90,90,180};
    const std::array<QString,3> labels{tr("↶ 90°"),tr("↷ 90°"),tr("180°")};
    for(int i=0;i<3;++i) {
        auto* button=new QPushButton(labels[i],display);
        manualRotation_[i]=button;
        button->setObjectName(QString("rotate%1").arg(i));
        button->setToolTip(tr("Rotate the last saved page by %1 degrees and update its file").arg(angles[i]));
        button->setMaximumWidth(66);
        pageTools->addWidget(button);
        connect(button,&QPushButton::clicked,this,[this,angle=angles[i]]{
            rotateLast(angle);
        });
    }
    viewLayout->addLayout(pageTools);
    info_=new QLabel(display);
    info_->setObjectName("imageInfo");
    info_->setTextFormat(Qt::PlainText);
    info_->setWordWrap(true);
    info_->setMinimumHeight(info_->fontMetrics().height());
    left->addWidget(info_);
    connect(previewView_,&QPushButton::clicked,this,&MainWindow::showPreview);
    connect(pageView_,&QPushButton::clicked,this,&MainWindow::showPage);
    connect(minus,&QPushButton::clicked,this,[this]{
        view_->zoom(1/1.25);
    });
    connect(plus,&QPushButton::clicked,this,[this]{
        view_->zoom(1.25);
    });
    connect(fit,&QPushButton::clicked,view_,&ImageView::fit);
    connect(actual,&QPushButton::clicked,view_,&ImageView::actualSize);
    connect(view_,&ImageView::cropChanged,this,[this](QRectF crop){
        crop_=crop;
        updateCropLabel();
    });
    // Live crop changes above stay in memory. Persist only the committed
    // mouse gesture to avoid QSettings disk writes on every mouse move.
    connect(view_, &ImageView::cropCommitted, this, &MainWindow::rememberCrop);
    auto* scans=new QGroupBox(tr("Scan settings"),panel);
    scanSettings_=scans;
    auto* form=new QFormLayout(scans);
    for(int i=0;i<3;++i) {
        dpi_[i]=new QComboBox(scans);
        dpi_[i]->setObjectName(QString("dpi%1").arg(i));
        dpi_[i]->setEditable(true);
        dpi_[i]->setInsertPolicy(QComboBox::NoInsert);
        dpi_[i]->addItems({"100","150","200","300","400","600","1200"});
        auto* validator=new QIntValidator(100,1200,dpi_[i]);
        auto locale=QLocale::c();
        locale.setNumberOptions(QLocale::RejectGroupSeparator);
        validator->setLocale(locale);
        dpi_[i]->setValidator(validator);
        dpi_[i]->setCurrentIndex(dpi_[i]->findText("300"));
        form->addRow(tr("%1 (dpi)").arg(modeText(Mode(i))),dpi_[i]);
        // Editable DPI may temporarily contain incomplete input. Keep the
        // last valid value and debounce persistence while the user types.
        connect(dpi_[i],&QComboBox::currentTextChanged,this,[this,i](const QString& text){
            bool ok=false;
            const int value=text.toInt(&ok);
            if(ok && value>=100 && value<=1200) {
                dpiValues_[i]=value;
                settingsTimer_.start();
            }
        });
        connect(dpi_[i]->lineEdit(),&QLineEdit::editingFinished,this,[this,i]{
            dpi_[i]->setEditText(QString::number(dpiValues_[i]));
            remember();
        });
    }
    cropLabel_=new QLabel(scans);
    form->addRow(tr("Scan area"),cropLabel_);
    previewButton_=new QPushButton(tr("Acquire preview"),scans);
    previewButton_->setObjectName("previewButton");
    resetCrop_=new QPushButton(tr("Full area"),scans);
    resetCrop_->setObjectName("fullArea");
    form->addRow(previewButton_,resetCrop_);
    connect(previewButton_,&QPushButton::clicked,this,[this]{
        startScan(Mode::Color,true);
    });
    connect(resetCrop_,&QPushButton::clicked,this,[this]{
        crop_=bounds_;
        view_->setCrop(crop_);
        updateCropLabel();
        rememberCrop();
    });
    right->addWidget(scans);
    auto* output=new QGroupBox(tr("Output"),panel);
    outputSettings_=output;
    auto* out=new QFormLayout(output);
    folder_=new QLineEdit(output);
    folder_->setObjectName("outputFolder");
    auto* browse=new QPushButton(tr("Browse…"),output);
    auto* folderRow=new QHBoxLayout;
    folderRow->addWidget(folder_,1);
    folderRow->addWidget(browse);
    out->addRow(tr("Folder"),folderRow);
    connect(browse,&QPushButton::clicked,this,&MainWindow::chooseFolder);
    prefix_=new QLineEdit(output);
    prefix_->setObjectName("outputPrefix");
    out->addRow(tr("Prefix"),prefix_);
    format_=new QComboBox(output);
    format_->setObjectName("outputFormat");
    // TIFF is optional: only advertise it when its Qt encoder is available.
    const auto formats=QImageWriter::supportedImageFormats();
    format_->addItem("PNG","png");
    format_->addItem("JPEG","jpg");
    if(formats.contains("tiff") || formats.contains("tif")) format_->addItem("TIFF","tif");
    out->addRow(tr("Format"),format_);
    rotation_=new QComboBox(output);
    rotation_->setObjectName("rotation");
    rotation_->addItems({tr("None"), tr("90° clockwise"), tr("90° counterclockwise"),
                         tr("180° on even numbers"), tr("180° on odd numbers")});
    out->addRow(tr("Rotation"),rotation_);
    connect(folder_, &QLineEdit::textChanged, this, [this]{
        outputChanged(false);
    });
    connect(prefix_, &QLineEdit::textChanged, this, [this]{
        outputChanged(false);
    });
    connect(folder_, &QLineEdit::editingFinished, this, &MainWindow::remember);
    connect(prefix_, &QLineEdit::editingFinished, this, &MainWindow::remember);
    connect(format_, &QComboBox::currentIndexChanged, this, [this]{
        outputChanged();
    });
    connect(rotation_,&QComboBox::currentIndexChanged,this,[this]{
        remember();
    });
    right->addWidget(output);
    auto* buttons=new QHBoxLayout;
    for(int i=0;i<3;++i) {
        scanButtons_[i]=new QPushButton(i==2?tr("B&&W"):modeText(Mode(i)),panel);
        scanButtons_[i]->setObjectName(QString("scan%1").arg(i));
        buttons->addWidget(scanButtons_[i]);
        connect(scanButtons_[i],&QPushButton::clicked,this,[this,i]{
            startScan(Mode(i));
        });
    }
    right->addLayout(buttons);
    remove_=new QPushButton(tr("Delete last page"),panel);
    remove_->setObjectName("deleteLast");
    cancel_=new QPushButton(tr("Cancel scan"),panel);
    cancel_->setObjectName("cancelScan");
    retry_=new QPushButton(tr("Retry saving"),panel);
    retry_->setObjectName("retrySave");
    discard_=new QPushButton(tr("Discard unsaved page"),panel);
    discard_->setObjectName("discardPage");
    for(auto* b:{remove_,cancel_,retry_,discard_}) right->addWidget(b);
    connect(remove_,&QPushButton::clicked,this,&MainWindow::deleteLast);
    connect(cancel_,&QPushButton::clicked,this,[this]{
        if(state_==State::Scanning){
            cancelRequested_=true;
            worker_->cancel();
            activity(tr("Cancelling…"));
            updateControls();
        }
    });
    connect(retry_,&QPushButton::clicked,this,&MainWindow::savePending);
    connect(discard_,&QPushButton::clicked,this,[this]{
        pending_={};
        waitForRelease(false);
        showPage();
    });
    right->addWidget(viewTools);
    right->addStretch();
    preferences_=new QPushButton(tr("Preferences…"),panel);
    preferences_->setObjectName("preferences");
    right->addWidget(preferences_);
    connect(preferences_,&QPushButton::clicked,this,&MainWindow::showPreferences);
    splitter->setStretchFactor(0,1);
    splitter->setStretchFactor(1,0);
    splitter->setSizes({530,310});
}
void MainWindow::compactInitialLayout() {
    // Preserve the height; size the initial viewport to a portrait platen.
    if(isMaximized() || isFullScreen()) return;
    const auto available=screen()->availableGeometry();
    resize(width(),std::min(height(),available.height()-frameGeometry().height()+height()));
    // Software policy: initial width follows the nominal 215.9 x 297.18 mm
    // portrait platen ratio; subsequent user resizing is unrestricted.
    const int portraitWidth=qRound(std::max(1,view_->height()-8)*215.9/297.18)+8;
    auto* display=splitter_->widget(0);
    auto* panel=splitter_->widget(1);
    const int leftWidth=std::max(display->minimumSizeHint().width(),portraitWidth+8);
    const int rightWidth=std::max(panel->minimumSizeHint().width(),panel->sizeHint().width());
    const int chrome=width()-splitter_->width();
    resize(std::min(leftWidth+rightWidth+splitter_->handleWidth()+chrome,available.width()-frameGeometry().width()+width()),height());
    splitter_->setSizes({leftWidth,rightWidth});
}
void MainWindow::showPreferences() {
    if(modalOpen_ || closing_ || state_!=State::Ready) return;
    modalOpen_=true;
    // Stage edits locally so Cancel and Restore Defaults do not immediately
    // mutate the session settings or trigger a scan.
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Preferences"));
    auto* layout=new QVBoxLayout(&dialog);
    auto* files=new QGroupBox(tr("File settings"),&dialog);
    auto* fileForm=new QFormLayout(files);
    auto* digits=spin(1,9,digits_,files);
    digits->setObjectName("preferenceDigits");
    auto* quality=spin(1,100,quality_,files);
    quality->setObjectName("preferenceQuality");
    quality->setSuffix(" %");
    fileForm->addRow(tr("Number of digits"),digits);
    fileForm->addRow(tr("JPEG quality"),quality);
    layout->addWidget(files);
    auto* scan=new QGroupBox(tr("Scan settings"),&dialog);
    auto* scanForm=new QFormLayout(scan);
    auto* threshold=spin(0,255,threshold_,scan);
    threshold->setObjectName("preferenceThreshold");
    scanForm->addRow(tr("Black and white threshold"),threshold);
    layout->addWidget(scan);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::RestoreDefaults,&dialog);
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons->button(QDialogButtonBox::RestoreDefaults),&QPushButton::clicked,&dialog,[=]{
        digits->setValue(4);
        quality->setValue(95);
        threshold->setValue(128);
    });
    const bool accepted=dialog.exec()==QDialog::Accepted;
    modalOpen_=false;
    if(accepted) {
        const bool widthChanged=digits_!=digits->value();
        digits_=digits->value();
        quality_=quality->value();
        threshold_=threshold->value();
        if(widthChanged) outputChanged();
        else remember();
    }
    finishOrClose();
}
void MainWindow::updatePageInfo(const QString& path) {
    const QFileInfo file(path);
    const auto mode=page_.depth()==1?Mode::Binary:page_.format()==QImage::Format_Grayscale8?Mode::Gray:Mode::Color;
    pageInfo_ = tr("%1  |  %2  |  %3 × %4 px  |  %5 dpi  |  %6 KiB")
        .arg(file.fileName(), modeText(mode), QString::number(page_.width()),
             QString::number(page_.height()), QString::number(qRound(page_.dotsPerMeterX() * 0.0254)),
             QString::number(file.size() / 1024));
}
void MainWindow::rotateLast(int degrees) {
    if(state_!=State::Ready || closing_ || modalOpen_ || !pageView_->isChecked() || page_.isNull() || !lastPageEligible_) return;
    state_=State::Rotating;
    activity(tr("Rotating last page…"));
    updateControls();
    // Pass the implicitly shared cached acquisition; the worker detaches
    // on modification. Keep displayed pixels unchanged until commit, and
    // avoid decoding/recompressing a previously saved JPEG.
    QMetaObject::invokeMethod(worker_,[worker=worker_,image=page_,degrees]{
        worker->rotateSaved(image,degrees);
    },Qt::QueuedConnection);
}
void MainWindow::onRotated(QImage image, QString error) {
    state_=State::Ready;
    if(error.isEmpty()) {
        page_=std::move(image);
        updatePageInfo(displayedPagePath_);
        showPage();
    } else showError(error);
    finishOrClose();
}
void MainWindow::restoreSettings() {
    // Widget signals also fire during restore. Suppress persistence and
    // output invalidation until the complete settings snapshot is applied.
    restoring_=true;
    for(int i=0;i<3;++i) {
        dpiValues_[i]=std::clamp(settings_.value(QString("dpi/%1").arg(i),300).toInt(),100,1200);
        const auto text=QString::number(dpiValues_[i]);
        dpi_[i]->setCurrentIndex(dpi_[i]->findText(text));
        dpi_[i]->setEditText(text);
    }
    threshold_=std::clamp(settings_.value("threshold",128).toInt(),0,255);
    folder_->setText(settings_.value("folder",QDir::homePath()).toString());
    prefix_->setText(settings_.value("prefix","scan_").toString());
    digits_=std::clamp(settings_.value("digits",4).toInt(),1,9);
    format_->setCurrentIndex(std::max(0,format_->findData(settings_.value("format","png"))));
    rotation_->setCurrentIndex(std::clamp(settings_.value("rotation",0).toInt(),0,4));
    quality_=std::clamp(settings_.value("quality",95).toInt(),1,100);
    crop_=settings_.value("crop").toRectF();
    restoreGeometry(settings_.value("geometry").toByteArray());
    if(settings_.value("portraitLayoutVersion",0).toInt()==2) splitter_->restoreState(settings_.value("splitter").toByteArray());
    restoring_=false;
    outputChanged();
}
void MainWindow::remember() {
    if(restoring_) return;
    settingsTimer_.stop();
    for(int i=0;i<3;++i) settings_.setValue(QString("dpi/%1").arg(i),dpiValues_[i]);
    settings_.setValue("threshold",threshold_);
    settings_.setValue("folder",folder_->text());
    settings_.setValue("prefix",prefix_->text());
    settings_.setValue("digits",digits_);
    settings_.setValue("format",format_->currentData());
    settings_.setValue("rotation",rotation_->currentIndex());
    settings_.setValue("quality",quality_);
}
void MainWindow::rememberCrop() {
    if (!restoring_) settings_.setValue("crop", crop_);
}
void MainWindow::outputChanged(bool persist) {
    if(restoring_) return;
    // Changing the output settings invalidates the previous deletion target.
    if (lastPageEligible_) {
        lastPageEligible_ = false;
        QMetaObject::invokeMethod(worker_, &Worker::forgetLastPage, Qt::QueuedConnection);
    }
    if (persist) remember();
    else settingsTimer_.start();
    updateControls();
}
void MainWindow::updateControls() {
    const bool ready = state_ == State::Ready && !closing_ && !modalOpen_;
    activityPanel_->setVisible(shutdownStarted_ || state_==State::Connecting || (state_==State::Scanning && (!displayingAcquisition_ || cancelRequested_)) ||
        (state_==State::Returning && interruptedReturn_) || state_==State::Saving || state_==State::Removing || state_==State::Rotating);
    scanSettings_->setEnabled(ready);
    outputSettings_->setEnabled(ready);
    previewButton_->setEnabled(ready);
    resetCrop_->setEnabled(ready);
    view_->setCropEditable(ready);
    for(auto* b:scanButtons_) b->setEnabled(ready);
    remove_->setEnabled(ready && lastPageEligible_);
    cancel_->setEnabled(state_==State::Scanning && !cancelRequested_ && !closing_);
    retry_->setVisible(state_==State::SaveFailed);
    discard_->setVisible(state_==State::SaveFailed);
    preferences_->setEnabled(ready);
    for(auto* b:manualRotation_) b->setEnabled(ready && pageView_->isChecked() && !page_.isNull() && lastPageEligible_);
    const bool canNavigate=state_!=State::Scanning && state_!=State::Saving &&
        !(state_==State::Returning && interruptedReturn_);
    previewView_->setEnabled(canNavigate && !preview_.isNull());
    pageView_->setEnabled(canNavigate && (!page_.isNull() || state_==State::SaveFailed));
    for(auto* button:navigation_) button->setEnabled(canNavigate);
    view_->setNavigationEnabled(canNavigate);
}
void MainWindow::updateCropLabel() {
    cropLabel_->setText(tr("%1 × %2 mm").arg(crop_.width(),0,'f',1).arg(crop_.height(),0,'f',1));
}
void MainWindow::activity(QString text) {
    activityLabel_->setText(std::move(text));
}
void MainWindow::showError(const QString& text) {
    if (modalOpen_) return;
    modalOpen_=true;
    auto* message=new QMessageBox(QMessageBox::Warning,tr("OpticBook 4800 Scanner"),text,QMessageBox::Ok,this);
    message->setObjectName("operationError");
    message->setTextFormat(Qt::PlainText);
    message->setAttribute(Qt::WA_DeleteOnClose);
    connect(message,&QDialog::finished,this,[this]{
        modalOpen_=false;
        finishOrClose();
    });
    message->open();
    updateControls();
}
void MainWindow::chooseFolder() {
    modalOpen_=true;
    const auto path=QFileDialog::getExistingDirectory(this,tr("Destination folder"),folder_->text());
    modalOpen_=false;
    if(!path.isEmpty()) folder_->setText(path);
    finishOrClose();
}
void MainWindow::tick() {
    // Cancellation cannot be queued behind a blocking acquisition. Repeat
    // the thread-safe request across sane_start, which may reset the backend
    // cancellation channel after the initial request.
    if(state_==State::Scanning && cancelRequested_) {
        worker_->cancel();
        return;
    }
    // A SANE read can finish before the backend releases the
    // scanner. Read only software activity here, not physical button events.
    if (state_ == State::Returning) {
        if (!pollPending_ && !modalOpen_) {
            pollPending_ = true;
            QMetaObject::invokeMethod(worker_, &Worker::pollBusy, Qt::QueuedConnection);
        }
        return;
    }
    // Bound queued polls to one even if the worker or GUI is temporarily slow.
    if(state_!=State::Ready || pollPending_ || closing_ || modalOpen_) return;
    pollPending_=true;
    QMetaObject::invokeMethod(worker_,&Worker::pollButtons,Qt::QueuedConnection);
}
void MainWindow::startScan(Mode mode,bool preview) {
    if(state_!=State::Ready || closing_ || modalOpen_) return;
    if(!preview) {
        if(!dpi_[int(mode)]->lineEdit()->hasAcceptableInput()) {
            showError(tr("Enter a resolution between 100 and 1200 dpi"));
            return;
        }
        pendingFormat_ = format_->currentData().toString();
        pendingQuality_ = quality_;
        pendingPath_.clear();
    }
    Request request{mode, dpiValues_[int(mode)], threshold_,
                    {crop_.left(), crop_.top(), crop_.right(), crop_.bottom()}, preview};
    previousInfo_=info_->text();
    displayingAcquisition_=false;
    previewRequest_=preview;
    cancelRequested_=false;
    state_=State::Scanning;
    // Reset the atomic cancellation flag before queueing, not on the worker
    // after a fast Cancel click could already have set it.
    worker_->arm();
    activity(preview?tr("Acquiring preview…"):tr("Scanning %1…").arg(modeText(mode)));
    updateControls();
    const auto rotation = Rotation(rotation_->currentIndex());
    const OutputSettings output{folder_->text(), prefix_->text(), pendingFormat_, digits_};
    QMetaObject::invokeMethod(worker_, [worker=worker_, request, rotation, output] {
        worker->scan(request, rotation, output);
    }, Qt::QueuedConnection);
}
void MainWindow::onAcquired(QImage image,QString error,bool cancelled) {
    // A late Cancel still wins over an image result queued to the GUI.
    // Suppress cancelled pixels and defer any real error until worker release.
    if(cancelRequested_ || cancelled || !error.isEmpty() || image.isNull()) {
        displayingAcquisition_=false;
        view_->clearAcquisition();
        info_->setText(previousInfo_);
        const bool discarded = cancelled || (cancelRequested_ && error.isEmpty());
        returnError_ = discarded ? QString() : (error.isEmpty() ? tr("Empty image") : error);
        waitForRelease(true);
        return;
    }
    if(previewRequest_) {
        displayingAcquisition_=false;
        view_->clearAcquisition();
        preview_=std::move(image);
        waitForRelease(false);
        showPreview();
        return;
    }
    pending_=std::move(image);
    // Replace the display-only sample with the complete oriented frame, but
    // do not commit it as the last saved page until publication succeeds.
    view_->showAcquisition(pending_);
    info_->setText(tr("Acquisition complete"));
    savePending();
}
void MainWindow::savePending() {
    if(pending_.isNull() || (state_!=State::Scanning && state_!=State::SaveFailed)) return;
    state_=State::Saving;
    activity(tr("Saving %1…").arg(QFileInfo(pendingPath_).fileName()));
    updateControls();
    // Retain pixels and the original destination until publication succeeds
    // or the user explicitly discards the page; retries never renumber it.
    QMetaObject::invokeMethod(worker_, [worker=worker_, image=pending_, path=pendingPath_,
                                       format=pendingFormat_, quality=pendingQuality_] {
        worker->save(image,path,format,quality);
    },Qt::QueuedConnection);
}
void MainWindow::onSaved(QString error) {
    displayingAcquisition_=false;
    view_->clearAcquisition();
    if(!error.isEmpty()) {
        // Keep the uncommitted page visible and prevent further acquisitions
        // until the user resolves the save failure.
        state_=State::SaveFailed;
        showPage();
        info_->setText(tr("Unsaved page — %1").arg(QFileInfo(pendingPath_).fileName()));
        showError(error);
        finishOrClose();
        return;
    }
    page_=std::move(pending_);
    pending_={};
    updatePageInfo(pendingPath_);
    displayedPagePath_ = pendingPath_;
    lastPageEligible_ = true;
    waitForRelease(false);
    showPage();
}
void MainWindow::waitForRelease(bool interrupted) {
    state_ = State::Returning;
    interruptedReturn_ = interrupted;
    if (interrupted) activity(tr("Finishing scan…"));
    updateControls();
    tick();
}
void MainWindow::deleteLast() {
    if(state_!=State::Ready || !lastPageEligible_ || closing_ || modalOpen_) return;
    state_=State::Removing;
    activity(tr("Deleting last page…"));
    updateControls();
    QMetaObject::invokeMethod(worker_, &Worker::remove, Qt::QueuedConnection);
}
void MainWindow::onRemoved(QString error) {
    if(error.isEmpty()) {
        lastPageEligible_ = false;
        displayedPagePath_.clear();
        page_={};
        pageInfo_.clear();
        showPage();
    }
    else showError(error);
    state_=State::Ready;
    finishOrClose();
}
void MainWindow::showPreview() {
    if(preview_.isNull()) return;
    previewView_->setChecked(true);
    view_->showImage(preview_,true,bounds_,crop_);
    info_->setText(tr("Full-platen preview  |  %1 × %2 px  |  100 dpi").arg(preview_.width()).arg(preview_.height()));
    updateControls();
}
void MainWindow::showPage() {
    pageView_->setChecked(true);
    if(state_==State::SaveFailed) {
        view_->showImage(pending_,false,{},{});
        info_->setText(tr("Unsaved page"));
    }  else {
        view_->showImage(page_,false,{},{});
        info_->setText(pageInfo_);
    }
    updateControls();
}
void MainWindow::finishOrClose() {
    updateControls();
    // A close request may arrive during acquisition, file work or a modal
    // event loop. Resume shutdown only after the outstanding operation settles.
    if(!closing_ || shutdownStarted_ || modalOpen_) return;
    if(state_==State::SaveFailed) {
        closing_=false;
        updateControls();
        showError(tr("Saving failed. Retry or discard the unsaved page before closing."));
        return;
    }
    if(state_!=State::Ready && state_!=State::Stopping) return;
    shutdownStarted_=true;
    timer_.stop();
    activity(tr("Closing scanner…"));
    updateControls();
    QMetaObject::invokeMethod(worker_,&Worker::shutdown,Qt::QueuedConnection);
}
void MainWindow::closeEvent(QCloseEvent* e) {
    // The worker has closed SANE on its own thread. Only now can the window
    // accept the close event and persist the final geometry/settings.
    if(shutdownComplete_) {
        settings_.setValue("geometry",saveGeometry());
        settings_.setValue("portraitLayoutVersion",2);
        settings_.setValue("splitter",splitter_->saveState());
        rememberCrop();
        remember();
        settings_.sync();
        e->accept();
        return;
    }
    e->ignore();
    if(modalOpen_) {
        closing_=true;
        return;
    }
    if(state_==State::SaveFailed) {
        showError(tr("Retry or discard the unsaved page before closing."));
        return;
    }
    closing_=true;
    if(state_==State::Scanning) {
        cancelRequested_=true;
        worker_->cancel();
        activity(tr("Cancelling before closing…"));
    }
    finishOrClose();
}
}
