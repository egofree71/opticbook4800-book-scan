// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Book scanning controls, settings and coordination of one page at a time.
 */
#include "MainWindow.h"
#include "ActivitySpinner.h"
#include "AboutDialog.h"
#include "Appearance.h"
#include "FooterLabel.h"
#include "FormatSettingsDialog.h"
#include "LiveImage.h"
#include "SettingsDialog.h"
#include <QCloseEvent>
#include <QAction>
#include <QIcon>
#include <QToolBar>
#include <QIntValidator>
#include <QLocale>
#include <QComboBox>
#include <QCheckBox>
#include <QStandardItemModel>
#include <QDir>
#include <QDialog>
#include <QScreen>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QStyle>
#include <QSplitter>
#include <QMessageBox>
#include <QDebug>
#include <QGridLayout>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace book {
namespace {
QImage emptyPlaten(const QRectF& bounds) {
    // Match the real 100-dpi preview's physical proportions without
    // manufacturing any raw scanner pixels for tonal adjustments.
    QImage image(qMax(1,qRound(bounds.width()*100/25.4)),
                 qMax(1,qRound(bounds.height()*100/25.4)),QImage::Format_RGB32);
    image.fill(Qt::black);
    return image;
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
MainWindow::MainWindow(StandbyTiming timing): worker_(new Worker(timing)) {
    settingsTimer_.setSingleShot(true);
    settingsTimer_.setInterval(500);
    connect(&settingsTimer_, &QTimer::timeout, this, &MainWindow::remember);
    buildUi();
    restoreSettings();
    // Nominal OpticBook 4800 platen, rounded like the backend SANE ranges.
    // These dimensions are only used for the editable view until opening.
    setPlatenBounds(QRectF(0,0,qRound(215.9*65536)/65536.0,qRound(297.18*65536)/65536.0));
    showPlaten();
    const auto resume=settings_.value("lastSavedPage").toMap();
    const auto folder=QDir::cleanPath(QDir(folder_->text()).absolutePath());
    const auto savedCrop=resume.value("crop").toRectF();
    const bool resumeMatches=!resume.isEmpty() && !folder_->text().isEmpty() &&
        resume.value("folder").toString()==folder && resume.value("prefix").toString()==prefix_->text() &&
        resume.value("format").toString()==format_->currentData().toString() &&
        savedCrop.isValid() && bounds_.contains(savedCrop);
    if (resumeMatches) {
        state_=State::Restoring;
        // Qt defaults to a smaller decoded-image limit than a full 1200-dpi page.
        // The worker separately validates dimensions before decoding.
        QImageReader::setAllocationLimit(600);
        activity(tr("Restoring last page…"));
    }
    scannerStatus_->setText(tr("Scanner not detected — check power, connections and driver installation, or press a scanner button."));
    scannerStatus_->show();
    // Restore widgets before starting the worker. Thereafter queued
    // operations serialize scanner and file work outside the GUI thread.
    worker_->moveToThread(&thread_);
    connect(&thread_,&QThread::finished,worker_,&QObject::deleteLater);
    connect(worker_,&Worker::waitingForScanner,this,[this]{
        pollPending_=false;
        finishOrClose();
    });
    connect(worker_,&Worker::opened,this,[this](QRectF bounds,bool adaptiveSupported,QString error){
        pollPending_=false;
        if (closing_ || state_==State::Stopping) { finishOrClose(); return; }
        if(error.isEmpty()) {
            sessionOpened_=true;
            adaptiveSupported_=adaptiveSupported;
            scannerAvailable_=true;
            // Do not disturb an in-progress crop gesture when the actual
            // geometry agrees with the nominal offline platen.
            if(bounds_!=bounds) {
                setPlatenBounds(bounds);
                if (platenDisplayed_) showPlaten();
            }
            scannerStatus_->clear();
            scannerStatus_->hide();
        } else {
            state_=State::Stopping;
            exitCode_=1;
            closing_=true;
            // Opening can complete while an offline output dialog is open.
            // Report a genuine opening failure before closing, after that dialog.
            openingError_=tr("Cannot open OpticBook 4800.\n\n%1\n\n"
                             "Check the scanner and compatible driver, then restart the application.").arg(error);
        }
        finishOrClose();
    });
    // A poll may finish after a GUI action or dialog changed eligibility.
    // Recheck the state when consuming the result, not only when scheduling it.
    connect(worker_,&Worker::polled,this,[this](int button,int availability,QString error,QString standbyNotice){
        pollPending_=false;
        const bool listened=panelPollPending_;
        const bool discardEvent=discardPanelResult_;
        if(listened) lastPanelPoll_.start();
        panelPollPending_=false;
        discardPanelResult_=false;
        const auto status=Worker::Availability(availability);
        scannerAvailable_=status==Worker::Availability::Present;
        QString message;
        switch (status) {
        case Worker::Availability::Present: message=standbyNotice; break;
        case Worker::Availability::Missing:
            message=tr("Scanner not detected — check power and connections or press a scanner button."); break;
        case Worker::Availability::PossibleStandby:
            message=tr("Scanner may be in standby — press a scanner button to wake it up."); break;
        case Worker::Availability::Unknown:
            message=tr("Scanner status unavailable — check the connection."); break;
        }
        if (!error.isEmpty()) {
            if(error!=lastPollError_) {
                lastPollError_=error;
                pollErrorShown_=false;
                qWarning() << error;
            }
            if(!pollErrorShown_ && scannerAvailable_ && !closing_ && !modalOpen_ && state_==State::Ready) {
                pollErrorShown_=true;
                showError(error);
            }
        } else if(listened) {
            // Presence-only checks do not establish recovery of the sensors.
            lastPollError_.clear();
            pollErrorShown_=false;
        }
        scannerStatus_->setText(message);
        scannerStatus_->setVisible(!message.isEmpty());
        updateControls();
        if(state_!=State::Ready || closing_ || modalOpen_ || !scannerAvailable_) return;
        if(discardEvent || !error.isEmpty()) return;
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
    connect(worker_, &Worker::busyPolled, this, [this](bool busy, QString error, QString cycleWarning) {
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
            else if (!cycleWarning.isEmpty()) showError(cycleWarning);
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
        view_->showAcquisition(std::move(image));
        info_->setText(tr("%1  |  %2%").arg(activityText_, QString::number(percent)));
    });
    connect(worker_,&Worker::acquired,this,&MainWindow::onAcquired);
    connect(worker_,&Worker::saved,this,&MainWindow::onSaved);
    connect(worker_,&Worker::resumeRecordChanged,this,[this](QVariantMap record){
        // Keep the output preferences and the resume record in the same sync.
        remember();
        if (record.isEmpty()) settings_.remove("lastSavedPage");
        else settings_.setValue("lastSavedPage",record);
        settings_.sync();
        if (settings_.status()!=QSettings::NoError) qWarning() << "Could not persist last saved page";
    });
    connect(worker_,&Worker::restored,this,[this](QImage image,QString path,QRectF crop){
        state_=State::Ready;
        if (!image.isNull()) {
            crop_=crop;
            rememberCrop();
            page_=std::move(image);
            displayedPagePath_=path;
            lastPageEligible_=true;
            updatePageInfo(path);
            showPage();
        } else showPlaten();
        if (!closing_) QMetaObject::invokeMethod(worker_,&Worker::openScanner,Qt::QueuedConnection);
        else pollPending_=false;
        finishOrClose();
    });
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
    show();
    if(settings_.value("portraitLayoutVersion",0).toInt()<3)
        QTimer::singleShot(0,this,&MainWindow::compactInitialLayout);
    pollPending_=true;
    startupRetry_.start();
    if (resumeMatches)
        QMetaObject::invokeMethod(worker_,[w=worker_,resume]{w->restorePage(resume);},Qt::QueuedConnection);
    else QMetaObject::invokeMethod(worker_,&Worker::openScanner,Qt::QueuedConnection);
}
MainWindow::~MainWindow() {
    hide(); // Finish focus-out/editing signals while members are still alive.
    timer_.stop();
    thread_.quit();
    thread_.wait();
}
void MainWindow::buildUi() {
    initializeToolbarResources();
    setWindowTitle(tr("OpticBook 4800 Book Scan"));
    resize(900,760);
    auto* central=new QWidget(this);
    auto* layout=new QVBoxLayout(central);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    auto* splitter=new QSplitter(central);
    splitter_=splitter;
    layout->addWidget(splitter,1);
    setCentralWidget(central);
    auto* display=new QWidget(splitter);
    auto* left=new QVBoxLayout(display);
    left->setContentsMargins(4,4,4,4);
    auto* panel=new QWidget(splitter);
    auto* right=new QVBoxLayout(panel);
    panel->setMinimumWidth(330);
    view_=new ImageView(display);
    view_->setObjectName("imageView");
    left->addWidget(view_,1);
    // Center the small transparent child without changing image geometry.
    auto* overlay=new QGridLayout(view_);
    overlay->setContentsMargins(0,0,0,0);
    spinner_=new ActivitySpinner(view_);
    spinner_->setObjectName("activitySpinner");
    overlay->addWidget(spinner_,0,0,Qt::AlignCenter);
    spinner_->hide();
    auto* footer=new QWidget(central);
    footer->setObjectName("sessionFooter");
    auto* footerRow=new QHBoxLayout(footer);
    footerRow->setContentsMargins(4,0,16,4);
    footerRow->setSpacing(16);
    info_=new FooterLabel(footer);
    info_->setObjectName("imageInfo");
    // Align metadata with the rendered magnifier artwork, not its button.
    info_->setContentsMargins(9,0,0,0);
    info_->setMinimumWidth(100);
    info_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    footerRow->addWidget(info_,1);
    scannerStatus_=new FooterLabel(footer);
    scannerStatus_->setObjectName("scannerStatus");
    scannerStatus_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    scannerStatus_->hide();
    footerRow->addWidget(scannerStatus_);
    layout->addWidget(footer);
    fullAreaAction_=new QAction(tr("Select entire platen"),view_);
    fullAreaAction_->setObjectName("selectEntirePlaten");
    view_->addAction(fullAreaAction_);
    connect(fullAreaAction_,&QAction::triggered,this,[this]{
        if(state_!=State::Ready || closing_ || modalOpen_ || !platenDisplayed_) return;
        crop_=bounds_;
        view_->setCrop(crop_);
        rememberCrop();
        updateCropInfo();
        fullAreaAction_->setEnabled(false);
    });
    connect(view_,&ImageView::cropChanged,this,[this](QRectF crop){
        crop_=crop;
        updateCropInfo();
        fullAreaAction_->setEnabled(state_==State::Ready && !closing_ && !modalOpen_ && platenDisplayed_ && crop_!=bounds_);
    });
    // Live crop changes above stay in memory. Persist only the committed
    // mouse gesture to avoid QSettings disk writes on every mouse move.
    connect(view_, &ImageView::cropCommitted, this, &MainWindow::rememberCrop);
    auto* scans=new QGroupBox(tr("Scan resolution (dpi)"),panel);
    scanSettings_=scans;
    auto* form=new QFormLayout(scans);
    for(int i=0;i<3;++i) {
        dpi_[i]=new QComboBox(scans);
        dpi_[i]->setObjectName(QString("dpi%1").arg(i));
        dpi_[i]->setEditable(true);
        dpi_[i]->setInsertPolicy(QComboBox::NoInsert);
        dpi_[i]->addItems({"100","200","300","600"});
        auto* validator=new QIntValidator(100,1200,dpi_[i]);
        auto locale=QLocale::c();
        locale.setNumberOptions(QLocale::RejectGroupSeparator);
        validator->setLocale(locale);
        dpi_[i]->setValidator(validator);
        dpi_[i]->setCurrentIndex(dpi_[i]->findText("300"));
        form->addRow(modeText(Mode(i)),dpi_[i]);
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
    right->addWidget(scans);
    auto* output=new QGroupBox(tr("Output"),panel);
    outputSettings_=output;
    auto* out=new QFormLayout(output);
    folder_=new QLineEdit(output);
    folder_->setObjectName("outputFolder");
    auto* browse=new QPushButton(output);
    browse->setObjectName("chooseOutputFolder");
    browse->setIcon(embeddedToolbarIcon(QStringLiteral("folder-open")));
    browse->setIconSize(QSize(20,20));
    browse->setToolTip(tr("Choose output folder"));
    browse->setAccessibleName(tr("Choose output folder"));
    folder_->ensurePolished();
    const int fieldHeight=folder_->sizeHint().height();
    browse->setFixedSize(fieldHeight,fieldHeight);
    auto* folderRow=new QHBoxLayout;
    folderRow->addWidget(folder_,1);
    folderRow->addWidget(browse);
    out->addRow(tr("Folder"),folderRow);
    connect(browse,&QPushButton::clicked,this,&MainWindow::chooseFolder);
    prefix_=new QLineEdit(output);
    prefix_->setObjectName("outputPrefix");
    prefixLabel_=new QLabel(tr("Prefix"),output);
    prefixLabel_->setBuddy(prefix_);
    out->addRow(prefixLabel_,prefix_);
    numbering_=new QCheckBox(tr("Automatic numbering"),output);
    numbering_->setObjectName("automaticNumbering");
    numbering_->setChecked(true);
    out->addRow(QString(),numbering_);
    format_=new QComboBox(output);
    format_->setObjectName("outputFormat");
    // TIFF is optional: only advertise it when its Qt encoder is available.
    const auto formats=QImageWriter::supportedImageFormats();
    format_->addItem("PNG","png");
    format_->addItem("JPEG","jpg");
    if(formats.contains("tiff") || formats.contains("tif")) format_->addItem("TIFF","tif");
    formatSettings_=new QPushButton(output);
    formatSettings_->setObjectName("formatSettings");
    formatSettings_->setIcon(embeddedToolbarIcon("settings"));
    formatSettings_->setIconSize(QSize(20,20));
    formatSettings_->setFixedSize(fieldHeight,fieldHeight);
    formatSettings_->setToolTip(tr("File format settings"));
    formatSettings_->setAccessibleName(tr("File format settings"));
    auto* formatRow=new QHBoxLayout;
    formatRow->addWidget(format_,1);
    formatRow->addWidget(formatSettings_);
    out->addRow(tr("Format"),formatRow);
    connect(formatSettings_,&QPushButton::clicked,this,&MainWindow::showFormatSettings);
    rotation_=new QComboBox(output);
    rotation_->setObjectName("rotation");
    rotation_->addItems({tr("None"), tr("90° clockwise"), tr("90° counterclockwise"),
                         tr("180° on even numbers"), tr("180° on odd numbers")});
    out->addRow(tr("Rotation"),rotation_);
    // Share the label column across both groups, including the alternate
    // filename label, so toggling numbering cannot shift the output fields.
    prefixLabel_->setText(tr("File name"));
    int labelWidth=0;
    for(auto* formLayout:{form,out}) {
        formLayout->setRowWrapPolicy(QFormLayout::DontWrapRows);
        formLayout->setLabelAlignment(Qt::AlignLeft);
        formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        formLayout->setHorizontalSpacing(6);
        for(int row=0;row<formLayout->rowCount();++row) {
            if(auto* item=formLayout->itemAt(row,QFormLayout::LabelRole)) {
                if(auto* label=qobject_cast<QLabel*>(item->widget())) {
                    label->ensurePolished();
                    labelWidth=std::max(labelWidth,label->sizeHint().width());
                }
            }
        }
    }
    prefixLabel_->setText(tr("Prefix"));
    labelWidth=std::max(labelWidth,prefixLabel_->sizeHint().width());
    for(auto* formLayout:{form,out}) {
        for(int row=0;row<formLayout->rowCount();++row) {
            if(auto* item=formLayout->itemAt(row,QFormLayout::LabelRole)) {
                if(auto* label=qobject_cast<QLabel*>(item->widget()))
                    label->setMinimumWidth(labelWidth);
            }
        }
    }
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
    connect(numbering_,&QCheckBox::toggled,this,[this]{
        updateNumberingControls();
        outputChanged();
    });
    connect(rotation_,&QComboBox::currentIndexChanged,this,[this]{
        remember();
    });
    right->addWidget(output);
    cancel_=new QPushButton(tr("Cancel scan"),panel);
    cancel_->setObjectName("cancelScan");
    cancel_->setIcon(cancel_->style()->standardIcon(QStyle::SP_DialogCancelButton, nullptr, cancel_));
    cancel_->setToolTip(tr("Cancel acquisition (Esc)"));
    cancelShortcut_=new QShortcut(QKeySequence(Qt::Key_Escape),this);
    cancelShortcut_->setAutoRepeat(false);
    connect(cancelShortcut_,&QShortcut::activated,cancel_,&QPushButton::click);
    retry_=new QPushButton(tr("Retry saving"),panel);
    retry_->setObjectName("retrySave");
    discard_=new QPushButton(tr("Discard unsaved page"),panel);
    discard_->setObjectName("discardPage");
    for(auto* b:{cancel_,retry_,discard_}) right->addWidget(b);
    connect(cancel_,&QPushButton::clicked,this,[this]{
        if(state_==State::Scanning && !cancelRequested_ && !closing_ && !modalOpen_){
            cancelRequested_=true;
            worker_->cancel();
            activity(tr("Cancelling…"));
            updateControls();
        }
    });
    connect(retry_,&QPushButton::clicked,this,&MainWindow::savePending);
    connect(discard_,&QPushButton::clicked,this,[this]{
        // Discard returns to the last saved page, not to a removed preview cache.
        pending_={};
        waitForRelease(false);
        showPage();
    });
    right->addStretch();
    buildToolbar();
    splitter->setStretchFactor(0,1);
    splitter->setStretchFactor(1,0);
    splitter->setSizes({530,360});
}
void MainWindow::buildToolbar() {
    auto* toolbar = new QToolBar(tr("Actions"), this);
    toolbar->setObjectName("mainToolbar");
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    // These are the only copies of the primary commands. Do not offer hiding them.
    toolbar->toggleViewAction()->setVisible(false);
    toolbar->setIconSize(QSize(40, 40));
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    addToolBar(Qt::TopToolBarArea, toolbar);

    auto addAction = [toolbar](const QString& name, const char* iconName, const QString& text) {
        auto* action = toolbar->addAction(embeddedToolbarIcon(QString::fromLatin1(iconName)), text);
        action->setObjectName(name);
        action->setToolTip(text);
        return action;
    };

    auto* plus = addAction("zoomIn", "zoom-in", tr("Zoom in"));
    auto* minus = addAction("zoomOut", "zoom-out", tr("Zoom out"));
    auto* fit = addAction("zoomFit", "zoom-fit", tr("Fit image to window"));
    auto* actual = addAction("zoomActual", "zoom-100", tr("Actual size (100%)"));
    navigationActions_ = {plus, minus, fit, actual};
    connect(plus, &QAction::triggered, this, [this]{ view_->zoom(1.25); });
    connect(minus, &QAction::triggered, this, [this]{ view_->zoom(1 / 1.25); });
    connect(fit, &QAction::triggered, view_, &ImageView::fit);
    connect(actual, &QAction::triggered, view_, &ImageView::actualSize);

    toolbar->addSeparator();
    const std::array<int, 2> angles{-90, 90};
    const std::array<const char*, 2> rotationIcons{"rotate-left", "rotate-right"};
    const std::array<QString, 2> rotationLabels{
        tr("Rotate last page 90° left"), tr("Rotate last page 90° right")};
    for (int i = 0; i < 2; ++i) {
        const auto name = QStringLiteral("rotate%1").arg(i);
        auto* action = addAction(name, rotationIcons[i], rotationLabels[i]);
        rotationActions_[i] = action;
        connect(action, &QAction::triggered, this, [this, angle = angles[i]]{ rotateLast(angle); });
    }

    toolbar->addSeparator();
    previewAction_ = addAction("acquirePreview", "preview", tr("Preview"));
    connect(previewAction_, &QAction::triggered, this, [this]{ startScan(Mode::Color, true); });
    const std::array<const char*, 3> scanIcons{"scan-color", "scan-grayscale", "scan-black-white"};
    const std::array<QString, 3> scanLabels{tr("Scan in color"), tr("Scan in grayscale"), tr("Scan in black and white")};
    for (int i = 0; i < 3; ++i) {
        const auto name = QStringLiteral("scan%1").arg(i);
        auto* action = addAction(name, scanIcons[i], scanLabels[i]);
        scanActions_[i] = action;
        connect(action, &QAction::triggered, this, [this, i]{ startScan(Mode(i)); });
    }

    toolbar->addSeparator();
    deleteAction_ = addAction("deleteLast", "delete", tr("Delete last page"));
    connect(deleteAction_, &QAction::triggered, this, &MainWindow::deleteLast);
    toolbar->addSeparator();
    settingsAction_ = addAction("preferences", "settings", tr("Image settings"));
    connect(settingsAction_, &QAction::triggered, this, &MainWindow::requestPreferences);
    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer)->setObjectName("aboutSpacer");
    aboutAction_ = addAction("about", "about", tr("About"));
    connect(aboutAction_, &QAction::triggered, this, &MainWindow::showAbout);
}
void MainWindow::showAbout() {
    if (modalOpen_ || closing_ || state_ != State::Ready) return;
    auto* dialog = new QDialog(this);
    beginDialog(dialog);
    populateAboutDialog(dialog, windowIcon());
    connect(dialog, &QDialog::finished, this, [this]{
        endDialog();
        finishOrClose();
    });
    dialog->open();
}
void MainWindow::compactInitialLayout() {
    // Preserve the height; size the initial viewport to a portrait platen.
    if(isMaximized() || isFullScreen()) return;
    const auto available=screen()->availableGeometry();
    const int maxWidth=available.width()-frameGeometry().width()+width();
    if(settings_.value("portraitLayoutVersion",0).toInt()==2) {
        // Widen an existing layout once instead of taking the additional
        // space from its preview. Respect the available screen width.
        const int rightWidth=std::max(splitter_->widget(1)->minimumWidth(),splitter_->sizes().at(1));
        resize(std::min(width()+50,maxWidth),height());
        splitter_->setSizes({std::max(1,splitter_->width()-splitter_->handleWidth()-rightWidth),rightWidth});
        return;
    }
    resize(width(),std::min(height(),available.height()-frameGeometry().height()+height()));
    // Software policy: initial width follows the nominal 215.9 x 297.18 mm
    // portrait platen ratio; subsequent user resizing is unrestricted.
    const int portraitWidth=qRound(std::max(1,view_->height()-8)*215.9/297.18)+8;
    auto* display=splitter_->widget(0);
    auto* panel=splitter_->widget(1);
    const int leftWidth=std::max(display->minimumSizeHint().width(),portraitWidth+8);
    const int rightWidth=std::max({panel->minimumWidth(),panel->minimumSizeHint().width(),panel->sizeHint().width()});
    const int chrome=width()-splitter_->width();
    resize(std::min(leftWidth+rightWidth+splitter_->handleWidth()+chrome,maxWidth),height());
    splitter_->setSizes({leftWidth,rightWidth});
}
void MainWindow::requestPreferences() {
    if(modalOpen_ || closing_ || state_!=State::Ready || !scannerAvailable_) return;
    if(!platenDisplayed_ || rawPreview_.isNull()) {
        settingsAfterPreview_=true;
        startScan(Mode::Color,true);
    } else showPreferences();
}
void MainWindow::setPlatenBounds(QRectF bounds) {
    const bool fullPlaten=!bounds_.isEmpty() && crop_==bounds_;
    bounds_=bounds;
    // Invalid stored geometry must never reach the view or a scan request.
    const bool finite=std::isfinite(crop_.x()) && std::isfinite(crop_.y()) &&
        std::isfinite(crop_.width()) && std::isfinite(crop_.height()) &&
        std::isfinite(crop_.right()) && std::isfinite(crop_.bottom());
    crop_=fullPlaten || !finite || !crop_.isValid() ? bounds_ : crop_.intersected(bounds_);
    if(crop_.isEmpty()) crop_=bounds_;
    else {
        // Enlarge older undersized selections and shift them inside the platen.
        crop_.setWidth(std::max(crop_.width(), MinimumScanExtentMm));
        crop_.setHeight(std::max(crop_.height(), MinimumScanExtentMm));
        if(crop_.right()>bounds_.right()) crop_.moveRight(bounds_.right());
        if(crop_.bottom()>bounds_.bottom()) crop_.moveBottom(bounds_.bottom());
    }
    rememberCrop();
}
void MainWindow::showPlaten() {
    platenDisplayed_=true;
    view_->showImage(rawPreview_.isNull() ? emptyPlaten(bounds_) :
                     adjustedPreview(rawPreview_,tones_[0],true),true,bounds_,crop_);
    updateCropInfo();
}
void MainWindow::updateNumberingControls() {
    const bool numbered=numbering_->isChecked();
    prefixLabel_->setText(numbered?tr("Prefix"):tr("File name"));
    auto* model=qobject_cast<QStandardItemModel*>(rotation_->model());
    for(int i=3;i<=4;++i) model->item(i)->setEnabled(numbered);
    if(!numbered && rotation_->currentIndex()>=3) rotation_->setCurrentIndex(0);
}
void MainWindow::showFormatSettings() {
    if(modalOpen_ || closing_ || state_!=State::Ready) return;
    const auto format=format_->currentData().toString();
    if(format!="jpg" && format!="tif") return;
    QDialog dialog(this);
    beginDialog(&dialog);
    const FormatSettingsDialog content(dialog,format,{quality_,tiffCompression_},cancel_->icon());
    const bool accepted=dialog.exec()==QDialog::Accepted;
    endDialog();
    if(accepted) {
        const auto values=content.values();
        if(format=="jpg") quality_=values.quality;
        else tiffCompression_=values.tiffCompression;
        remember();
    }
    finishOrClose();
}
void MainWindow::showPreferences() {
    if(modalOpen_ || closing_ || state_!=State::Ready) return;
    // Interlock commands before building the modal content, and commit only
    // once the dialog has released the interlock.
    QDialog dialog(this);
    beginDialog(&dialog);
    const bool adaptiveEditable=adaptiveSupported_;
    const SettingsDialog content(dialog,{tones_,threshold_,adaptiveThreshold_},
        {platenDisplayed_?rawPreview_:QImage{},bounds_,crop_},adaptiveEditable,cancel_->icon());
    const bool accepted=dialog.exec()==QDialog::Accepted;
    endDialog();
    if(accepted) {
        const auto values=content.values();
        threshold_=values.threshold;
        if(adaptiveEditable) adaptiveThreshold_=values.adaptiveThreshold;
        tones_=values.tones;
        if(platenDisplayed_ && !rawPreview_.isNull()) showPlaten();
        remember();
    }
    finishOrClose();
}
void MainWindow::updatePageInfo(const QString& path) {
    const QFileInfo file(path);
    const auto mode=page_.depth()==1?Mode::Binary:page_.format()==QImage::Format_Grayscale8?Mode::Gray:Mode::Color;
    const qint64 bytes=file.size();
    const QString size=bytes<1000000 ? tr("%1 KB").arg(bytes/1000) :
        tr("%1 MB").arg(QString::number(bytes/1000000.0,'f',1));
    pageInfo_ = tr("%1  |  %2  |  %3 × %4 px  |  %5 dpi  |  %6")
        .arg(file.fileName(), modeText(mode), QString::number(page_.width()),
             QString::number(page_.height()), QString::number(qRound(page_.dotsPerMeterX() * 0.0254)),
             size);
}
void MainWindow::rotateLast(int degrees) {
    if(state_!=State::Ready || closing_ || modalOpen_ || platenDisplayed_ || page_.isNull() || !lastPageEligible_) return;
    previousInfo_=info_->text();
    state_=State::Rotating;
    activity(tr("Rotating last page…"));
    updateControls();
    // Pass the implicitly shared cached acquisition; the worker detaches
    // on modification. Keep displayed pixels unchanged until commit, and
    // avoid decoding again during the session. Use the current encoder settings.
    QMetaObject::invokeMethod(worker_,[worker=worker_,image=page_,degrees,quality=quality_,compression=tiffCompression_]{
        worker->rotateSaved(image,degrees,quality,compression);
    },Qt::QueuedConnection);
}
void MainWindow::onRotated(QImage image, QString error) {
    state_=State::Ready;
    if(error.isEmpty()) {
        page_=std::move(image);
        updatePageInfo(displayedPagePath_);
        showPage();
    } else {
        info_->setText(previousInfo_);
        showError(error);
    }
    finishOrClose();
}
void MainWindow::restoreSettings() {
    // Widget signals also fire during restore. Suppress persistence and
    // output invalidation until the complete settings snapshot is applied.
    applyingSettings_=true;
    for(int i=0;i<3;++i) {
        dpiValues_[i]=std::clamp(settings_.value(QString("dpi/%1").arg(i),300).toInt(),100,1200);
        const auto text=QString::number(dpiValues_[i]);
        dpi_[i]->setCurrentIndex(dpi_[i]->findText(text));
        dpi_[i]->setEditText(text);
    }
    threshold_=std::clamp(settings_.value("threshold",129).toInt(),0,255);
    // Legacy settings saved 128 even without an explicit choice. Preserve
    // stored values; a non-default legacy threshold also preserves manual mode.
    const bool legacyManual=settings_.contains("threshold") && threshold_!=128;
    adaptiveThreshold_=settings_.value("adaptiveThreshold",!legacyManual).toBool();
    settings_.remove("automaticStandby"); // Obsolete development-build preference.
    const bool legacyTone=settings_.value("tone/version",0).toInt()<2;
    // Combined old corrections cannot be converted reliably. Reset only
    // legacy tonal values; retain the other preferences.
    settings_.remove("tone/noticePending"); // Obsolete development-build flag.
    for(int i=0;i<2;++i) {
        const QString key=i==0?"color/":"gray/";
        auto& tone=tones_[i];
        tone=defaultToneSettings(i==0);
        if(legacyTone) continue;
        tone.gamma=std::clamp(settings_.value(key+"gamma",tone.gamma).toInt(),ToneSettings::minGamma,ToneSettings::maxGamma);
        tone.brightness=std::clamp(settings_.value(key+"brightness",tone.brightness).toInt(),-100,100);
        tone.contrast=std::clamp(settings_.value(key+"contrast",tone.contrast).toInt(),-100,100);
        if(i==0) tone.saturation=std::clamp(settings_.value(key+"saturation",tone.saturation).toInt(),-100,100);
    }
    folder_->setText(settings_.value("folder",QDir::homePath()).toString());
    prefix_->setText(settings_.value("prefix","scan_").toString());
    numbering_->setChecked(settings_.value("automaticNumbering",true).toBool());
    format_->setCurrentIndex(std::max(0,format_->findData(settings_.value("format","png"))));
    rotation_->setCurrentIndex(std::clamp(settings_.value("rotation",0).toInt(),0,4));
    updateNumberingControls();
    quality_=std::clamp(settings_.value("quality",95).toInt(),1,100);
    tiffCompression_=std::clamp(settings_.value("tiffCompression",1).toInt(),0,1);
    crop_=settings_.value("crop").toRectF();
    restoreGeometry(settings_.value("geometry").toByteArray());
    if(settings_.value("portraitLayoutVersion",0).toInt()>=2) splitter_->restoreState(settings_.value("splitter").toByteArray());
    applyingSettings_=false;
    outputChanged();
}
void MainWindow::remember() {
    if(applyingSettings_) return;
    settingsTimer_.stop();
    for(int i=0;i<3;++i) settings_.setValue(QString("dpi/%1").arg(i),dpiValues_[i]);
    settings_.setValue("threshold",threshold_);
    settings_.setValue("adaptiveThreshold",adaptiveThreshold_);
    for(int i=0;i<2;++i) {
        const QString key=i==0?"color/":"gray/";
        const auto& tone=tones_[i];
        settings_.setValue(key+"gamma",tone.gamma);
        settings_.setValue(key+"brightness",tone.brightness);
        settings_.setValue(key+"contrast",tone.contrast);
        if(i==0) settings_.setValue(key+"saturation",tone.saturation);
    }
    settings_.setValue("tone/version",2);
    settings_.setValue("folder",folder_->text());
    settings_.setValue("prefix",prefix_->text());
    settings_.remove("digits");
    settings_.setValue("automaticNumbering",numbering_->isChecked());
    settings_.setValue("tiffCompression",tiffCompression_);
    settings_.setValue("format",format_->currentData());
    settings_.setValue("rotation",rotation_->currentIndex());
    settings_.setValue("quality",quality_);
}
void MainWindow::rememberCrop() {
    if (!applyingSettings_) settings_.setValue("crop", crop_);
}
void MainWindow::outputChanged(bool persist) {
    if(applyingSettings_) return;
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
    spinner_->setVisible(shutdownStarted_ ||
        state_==State::Restoring || state_==State::Scanning || state_==State::Returning || state_==State::Saving ||
        state_==State::Removing || state_==State::Rotating);
    scanSettings_->setEnabled(ready);
    outputSettings_->setEnabled(ready);
    const auto format=format_->currentData().toString();
    formatSettings_->setEnabled(ready && (format=="jpg" || format=="tif"));
    previewAction_->setEnabled(ready && scannerAvailable_);
    view_->setCropEditable(ready);
    fullAreaAction_->setEnabled(ready && platenDisplayed_ && crop_!=bounds_);
    view_->setContextMenuPolicy(ready && platenDisplayed_ ? Qt::ActionsContextMenu : Qt::NoContextMenu);
    for(auto* action:scanActions_) action->setEnabled(ready && scannerAvailable_);
    deleteAction_->setEnabled(ready && lastPageEligible_);
    const bool acquiring = state_==State::Scanning;
    const bool canCancel = acquiring && !cancelRequested_ && !closing_ && !modalOpen_;
    cancel_->setText(cancelRequested_ && acquiring ? tr("Cancelling…") : tr("Cancel scan"));
    cancel_->setVisible(acquiring);
    cancel_->setEnabled(canCancel);
    cancelShortcut_->setEnabled(canCancel);
    retry_->setVisible(state_==State::SaveFailed);
    discard_->setVisible(state_==State::SaveFailed);
    settingsAction_->setEnabled(ready && scannerAvailable_);
    aboutAction_->setEnabled(ready);
    for(auto* action:rotationActions_) action->setEnabled(ready && !platenDisplayed_ && !page_.isNull() && lastPageEligible_);
    const bool canInteract=state_!=State::Restoring && state_!=State::Scanning && state_!=State::Saving &&
        !(state_==State::Returning && interruptedReturn_);
    // A Ready controller does not imply that the view contains an image.
    const bool hasInteractiveImage = canInteract && view_->hasCachedImage();
    const bool canZoom = hasInteractiveImage && !platenDisplayed_;
    for(auto* action:navigationActions_) action->setEnabled(canZoom);
    view_->setInteractionEnabled(hasInteractiveImage);
    // Keep the notification visible through intermediate page/return updates.
    if(explicitClose_ && closing_ && !shutdownStarted_ &&
       (state_==State::Saving || state_==State::Returning || state_==State::Removing || state_==State::Rotating))
        info_->setText(tr("Closing after the current operation…"));
}
void MainWindow::updateCropInfo() {
    if (platenDisplayed_)
        info_->setText(tr("Scan area: %1 × %2 mm").arg(crop_.width(),0,'f',1).arg(crop_.height(),0,'f',1));
}
void MainWindow::activity(QString text) {
    activityText_=std::move(text);
    info_->setText(activityText_);
}
void MainWindow::showError(const QString& text) {
    // An explicit exit must not create another acknowledgment barrier.
    // A failed save is the exception: the user still owns an unsaved page.
    if(explicitClose_ && state_!=State::SaveFailed) {
        qWarning() << text;
        return;
    }
    if (modalOpen_) return;
    auto* message=new QMessageBox(QMessageBox::Warning,tr("OpticBook 4800 Book Scan"),text,QMessageBox::Ok,this);
    beginDialog(message);
    message->setObjectName("operationError");
    message->setTextFormat(Qt::PlainText);
    message->setAttribute(Qt::WA_DeleteOnClose);
    connect(message,&QDialog::finished,this,[this]{
        endDialog();
        finishOrClose();
    });
    message->open();
}
void MainWindow::chooseFolder() {
    if(modalOpen_ || closing_ || state_!=State::Ready) return;
    QFileDialog dialog(this,tr("Destination folder"),folder_->text());
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly);
    beginDialog(&dialog);
    const bool accepted=dialog.exec()==QDialog::Accepted;
    endDialog();
    if(accepted && !dialog.selectedFiles().isEmpty())
        folder_->setText(dialog.selectedFiles().first());
    finishOrClose();
}
void MainWindow::beginDialog(QDialog* dialog) {
    modalOpen_=true;
    activeDialog_=dialog;
    panelContinuityLost_=true;
    if(panelPollPending_) discardPanelResult_=true;
    updateControls();
}
void MainWindow::endDialog() {
    activeDialog_.clear();
    modalOpen_=false;
}
void MainWindow::tick() {
    if(!sessionOpened_) {
        if(state_==State::Ready && !closing_ && !modalOpen_ && !pollPending_ && startupRetry_.elapsed()>=2500) {
            pollPending_=true;
            startupRetry_.restart();
            QMetaObject::invokeMethod(worker_,&Worker::openScanner,Qt::QueuedConnection);
        }
        return;
    }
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
    if((state_!=State::Ready && state_!=State::SaveFailed) || pollPending_ || closing_) return;
    pollPending_=true;
    // The driver drains retained endpoint events after a gap > 3000 ms.
    // For a short dialog, preserve that gap from the last completed sensor
    // poll (including an in-flight one). Presence/standby checks continue.
    constexpr qint64 panelDrainGapMs=3100;
    const bool drainReady=!panelContinuityLost_ || !lastPanelPoll_.isValid() ||
        lastPanelPoll_.elapsed()>=panelDrainGapMs;
    const bool listen=state_==State::Ready && !modalOpen_ && drainReady;
    panelPollPending_=listen;
    if(listen) panelContinuityLost_=false;
    QMetaObject::invokeMethod(worker_,[w=worker_,listen]{w->pollIdle(listen);},Qt::QueuedConnection);
}
void MainWindow::startScan(Mode mode,bool preview) {
    if(state_!=State::Ready || closing_ || modalOpen_ || !scannerAvailable_) return;
    if(!preview) {
        if(!dpi_[int(mode)]->lineEdit()->hasAcceptableInput()) {
            showError(tr("Enter a resolution between 100 and 1200 dpi"));
            return;
        }
        pendingFormat_ = format_->currentData().toString();
        pendingQuality_ = quality_;
        pendingTiffCompression_ = tiffCompression_;
        pendingOverwrite_ = false;
        // Literal destinations require approval before a scan can start.
        // Numbered acquisitions retain the existing atomic no-replace policy.
        if(!numbering_->isChecked()) {
            QString path;
            try {
                path=pagePath(folder_->text(),prefix_->text(),0,pendingFormat_);
                if(!QFileInfo(folder_->text()).isDir())
                    throw std::runtime_error("Destination folder does not exist");
            } catch(const std::exception& e) {
                showError(QString::fromUtf8(e.what()));
                return;
            }
            const QFileInfo target(path);
            if(target.exists() || target.isSymLink()) {
                if(!target.isFile() || target.isSymLink()) {
                    showError(tr("Destination is not a regular file."));
                    return;
                }
                QMessageBox confirm(QMessageBox::Question,tr("Replace file?"),
                    tr("The file already exists:\n%1\n\nReplace it with the new scan?").arg(path),
                    QMessageBox::Yes|QMessageBox::Cancel,this);
                confirm.setObjectName("confirmOverwrite");
                confirm.setTextFormat(Qt::PlainText);
                confirm.setDefaultButton(QMessageBox::Cancel);
                confirm.setEscapeButton(QMessageBox::Cancel);
                beginDialog(&confirm);
                pendingOverwrite_=confirm.exec()==QMessageBox::Yes;
                endDialog();
                finishOrClose();
                if(!pendingOverwrite_ || closing_) return;
            }
        }
        pendingPath_.clear();
    }
    Request request{mode, dpiValues_[int(mode)], threshold_,
                    {crop_.left(), crop_.top(), crop_.right(), crop_.bottom()}, preview, adaptiveThreshold_};
    previousInfo_=info_->text();
    previewRequest_=preview;
    cancelRequested_=false;
    state_=State::Scanning;
    // Reset the atomic cancellation flag before queueing, not on the worker
    // after a fast Cancel click could already have set it.
    worker_->arm();
    activity(preview?tr("Acquiring preview…"):tr("Scanning %1…").arg(modeText(mode)));
    updateControls();
    const auto rotation = Rotation(rotation_->currentIndex());
    const OutputSettings output{folder_->text(), prefix_->text(), pendingFormat_, numbering_->isChecked(), pendingOverwrite_};
    const ToneSettings tone=mode==Mode::Binary?ToneSettings{}:tones_[int(mode)];
    QMetaObject::invokeMethod(worker_, [worker=worker_, request, rotation, output, tone] {
        worker->scan(request, rotation, output, tone);
    }, Qt::QueuedConnection);
}
void MainWindow::onAcquired(QImage image,QString error,bool cancelled) {
    // A late Cancel still wins over an image result queued to the GUI.
    // Suppress cancelled pixels and defer any real error until worker release.
    if(cancelRequested_ || cancelled || !error.isEmpty() || image.isNull()) {
        view_->clearAcquisition();
        info_->setText(previousInfo_);
        const bool discarded = cancelled || (cancelRequested_ && error.isEmpty());
        returnError_ = discarded ? QString() : (error.isEmpty() ? tr("Empty image") : error);
        waitForRelease(true);
        return;
    }
    if(previewRequest_) {
        view_->clearAcquisition();
        // Refresh pixels without changing the selection used to resume a book.
        rawPreview_=std::move(image);
        showPlaten();
        waitForRelease(false);
        return;
    }
    pending_=std::move(image);
    // Replace the display-only sample with the complete oriented frame, but
    // do not commit it as the last saved page until publication succeeds.
    view_->showAcquisition(pending_);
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
                                       format=pendingFormat_, quality=pendingQuality_,
                                       compression=pendingTiffCompression_, overwrite=pendingOverwrite_] {
        worker->save(image,path,format,quality,compression,overwrite);
    },Qt::QueuedConnection);
}
void MainWindow::onSaved(QString error, bool overwrite) {
    pendingOverwrite_=overwrite;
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
    updateControls();
    tick();
}
void MainWindow::deleteLast() {
    if(state_!=State::Ready || !lastPageEligible_ || closing_ || modalOpen_) return;
    previousInfo_=info_->text();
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
    else {
        info_->setText(previousInfo_);
        showError(error);
    }
    state_=State::Ready;
    finishOrClose();
}
void MainWindow::showPage() {
    platenDisplayed_=false;
    rawPreview_={};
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
    // A close request may arrive during acquisition, file work or a modal
    // event loop. Resume shutdown only after the outstanding operation settles.
    if(!closing_ && !modalOpen_ && state_==State::Ready && settingsAfterPreview_) {
        settingsAfterPreview_=false;
        // Reserve the modal interlock until the queued opening. Do not run
        // a nested event loop inside a worker or error-dialog signal handler.
        modalOpen_=true;
        updateControls();
        QTimer::singleShot(0,this,[this]{
            modalOpen_=false;
            if(closing_) finishOrClose();
            else showPreferences();
        });
        return;
    }
    updateControls();
    if(!closing_ || shutdownStarted_ || modalOpen_) return;
    if(!openingError_.isEmpty()) {
        const auto error=openingError_;
        openingError_.clear();
        showError(error);
        if(modalOpen_) return;
    }
    settingsAfterPreview_=false;
    if(state_==State::SaveFailed) {
        closing_=false;
        explicitClose_=false;
        updateControls();
        showError(tr("Saving failed. Retry or discard the unsaved page before closing."));
        return;
    }
    if(state_!=State::Ready && state_!=State::Stopping) return;
    shutdownStarted_=true;
    timer_.stop();
    activity(tr("Closing scanner…"));
    updateControls();
    const bool safeToArm=state_==State::Ready;
    QMetaObject::invokeMethod(worker_,[w=worker_,safeToArm]{w->shutdown(safeToArm);},Qt::QueuedConnection);
}
void MainWindow::closeEvent(QCloseEvent* e) {
    // The worker has closed SANE on its own thread. Only now can the window
    // accept the close event and persist the final geometry/settings.
    if(shutdownComplete_) {
        settings_.setValue("geometry",saveGeometry());
        settings_.setValue("portraitLayoutVersion",3);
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
        explicitClose_=true;
        // Reject staged edits and confirmations; their normal completion
        // paths release the interlock. SaveFailed still protects the page.
        if(activeDialog_) activeDialog_->reject();
        return;
    }
    if(state_==State::SaveFailed) {
        showError(tr("Retry or discard the unsaved page before closing."));
        return;
    }
    closing_=true;
    explicitClose_=true;
    if(state_==State::Scanning) {
        cancelRequested_=true;
        worker_->cancel();
        activity(tr("Cancelling before closing…"));
    }
    finishOrClose();
}
}
