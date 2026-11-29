/** @file
 * @brief Book scanning controls, settings and coordination of one page at a time.
 */
#include "MainWindow.h"
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImageWriter>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace book {
namespace {
QSpinBox* spin(int min,int max,int value,QWidget* parent) {
    auto* box=new QSpinBox(parent); box->setRange(min,max); box->setValue(value); return box;
}
QString modeText(Mode mode) {
    switch(mode) { case Mode::Color: return QObject::tr("Color"); case Mode::Gray: return QObject::tr("Grayscale"); case Mode::Binary: return QObject::tr("Black & white"); }
    return {};
}
}
MainWindow::MainWindow(): worker_(new Worker) {
    buildUi(); restoreSettings();
    worker_->moveToThread(&thread_);
    connect(&thread_,&QThread::finished,worker_,&QObject::deleteLater);
    connect(worker_,&Worker::opened,this,[this](QRectF bounds,QString error){
        if(error.isEmpty()) {
            bounds_=bounds; crop_=crop_.intersected(bounds_);
            if(crop_.width()<1 || crop_.height()<1) crop_=bounds_;
            view_->setCrop(crop_); state_=State::Ready; status(tr("Ready")); updateCropLabel(); remember();
        } else { state_=State::Disconnected; status(error); }
        finishOrClose();
    });
    connect(worker_,&Worker::polled,this,[this](int button,QString error){
        pollPending_=false;
        if(state_!=State::Ready || closing_ || choosingFolder_) return;
        if(!error.isEmpty()) { status(error); return; }
        switch(Button(button)) {
        case Button::Color: startScan(Mode::Color); break;
        case Button::Gray: startScan(Mode::Gray); break;
        case Button::Binary: startScan(Mode::Binary); break;
        case Button::Delete: deleteLast(); break;
        case Button::None: break;
        }
    });
    connect(worker_,&Worker::acquired,this,&MainWindow::onAcquired);
    connect(worker_,&Worker::saved,this,&MainWindow::onSaved);
    connect(worker_,&Worker::removed,this,&MainWindow::onRemoved);
    connect(worker_,&Worker::shutDown,this,[this]{ shutdownComplete_=true; thread_.quit(); close(); });
    thread_.start();
    connect(&timer_,&QTimer::timeout,this,&MainWindow::tick); timer_.start(220);
    updateControls(); connectScanner();
}
MainWindow::~MainWindow() { timer_.stop(); thread_.quit(); thread_.wait(); }
void MainWindow::buildUi() {
    setWindowTitle(tr("OpticBook 4800 Scanner")); resize(1080,760);
    auto* splitter=new QSplitter(this); setCentralWidget(splitter);
    auto* display=new QWidget(splitter); auto* left=new QVBoxLayout(display);
    auto* tools=new QHBoxLayout;
    previewView_=new QPushButton(tr("Preview / Crop"),display); pageView_=new QPushButton(tr("Last page"),display);
    tools->addWidget(previewView_); tools->addWidget(pageView_); tools->addStretch();
    auto* minus=new QPushButton(tr("−"),display); auto* plus=new QPushButton(tr("+"),display);
    auto* fit=new QPushButton(tr("Fit"),display); auto* actual=new QPushButton(tr("100%"),display);
    for(auto* button:{minus,plus,fit,actual}) tools->addWidget(button);
    left->addLayout(tools); view_=new ImageView(display); view_->setObjectName("imageView"); left->addWidget(view_,1);
    info_=new QLabel(display); info_->setWordWrap(true); left->addWidget(info_);
    connect(previewView_,&QPushButton::clicked,this,&MainWindow::showPreview);
    connect(pageView_,&QPushButton::clicked,this,&MainWindow::showPage);
    connect(minus,&QPushButton::clicked,this,[this]{view_->zoom(1/1.25);});
    connect(plus,&QPushButton::clicked,this,[this]{view_->zoom(1.25);});
    connect(fit,&QPushButton::clicked,view_,&ImageView::fit); connect(actual,&QPushButton::clicked,view_,&ImageView::actualSize);
    connect(view_,&ImageView::cropChanged,this,[this](QRectF crop){crop_=crop; updateCropLabel(); remember();});
    auto* panel=new QWidget(splitter); auto* right=new QVBoxLayout(panel); panel->setMinimumWidth(300);
    connect_=new QPushButton(tr("Connect scanner"),panel); right->addWidget(connect_); connect(connect_,&QPushButton::clicked,this,&MainWindow::connectScanner);
    auto* scans=new QGroupBox(tr("Scan settings"),panel); scanSettings_=scans; auto* form=new QFormLayout(scans);
    for(int i=0;i<3;++i) {
        dpi_[i]=spin(100,1200,300,scans); dpi_[i]->setSuffix(tr(" dpi")); dpi_[i]->setSingleStep(50); form->addRow(modeText(Mode(i)),dpi_[i]);
        connect(dpi_[i],&QSpinBox::valueChanged,this,[this]{remember();});
    }
    threshold_=spin(0,255,128,scans); form->addRow(tr("B&W threshold"),threshold_); connect(threshold_,&QSpinBox::valueChanged,this,[this]{remember();});
    cropLabel_=new QLabel(scans); form->addRow(tr("Scan area"),cropLabel_);
    previewButton_=new QPushButton(tr("New preview"),scans); previewButton_->setObjectName("previewButton"); resetCrop_=new QPushButton(tr("Full area"),scans);
    form->addRow(previewButton_,resetCrop_);
    connect(previewButton_,&QPushButton::clicked,this,[this]{startScan(Mode::Color,true);});
    connect(resetCrop_,&QPushButton::clicked,this,[this]{crop_=bounds_; view_->setCrop(crop_); updateCropLabel(); remember();});
    right->addWidget(scans);
    auto* output=new QGroupBox(tr("Output"),panel); outputSettings_=output; auto* out=new QFormLayout(output);
    folder_=new QLineEdit(output); folder_->setObjectName("outputFolder"); auto* browse=new QPushButton(tr("Browse…"),output); auto* folderRow=new QHBoxLayout; folderRow->addWidget(folder_,1); folderRow->addWidget(browse); out->addRow(tr("Folder"),folderRow);
    connect(browse,&QPushButton::clicked,this,&MainWindow::chooseFolder);
    prefix_=new QLineEdit(output); out->addRow(tr("Prefix"),prefix_);
    digits_=spin(1,9,4,output); out->addRow(tr("Digits"),digits_);
    next_=spin(1,999999998,1,output); next_->setObjectName("nextNumber"); out->addRow(tr("Next number"),next_);
    format_=new QComboBox(output);
    const auto formats=QImageWriter::supportedImageFormats();
    format_->addItem("PNG","png"); format_->addItem("JPEG","jpg");
    if(formats.contains("tiff") || formats.contains("tif")) format_->addItem("TIFF","tif");
    out->addRow(tr("Format"),format_);
    quality_=spin(1,100,95,output); out->addRow(tr("JPEG quality"),quality_);
    rotation_=new QComboBox(output); rotation_->setObjectName("rotation"); rotation_->addItems({tr("None"),tr("90° clockwise"),tr("90° counterclockwise"),tr("180° on even numbers"),tr("180° on odd numbers")}); out->addRow(tr("Rotation"),rotation_);
    nextName_=new QLabel(output); nextName_->setWordWrap(true); out->addRow(tr("Next file"),nextName_);
    connect(folder_,&QLineEdit::textChanged,this,&MainWindow::outputChanged); connect(prefix_,&QLineEdit::textChanged,this,&MainWindow::outputChanged);
    connect(digits_,&QSpinBox::valueChanged,this,&MainWindow::outputChanged); connect(next_,&QSpinBox::valueChanged,this,&MainWindow::outputChanged);
    connect(format_,&QComboBox::currentIndexChanged,this,&MainWindow::outputChanged);
    connect(rotation_,&QComboBox::currentIndexChanged,this,[this]{remember();}); connect(quality_,&QSpinBox::valueChanged,this,[this]{remember();});
    right->addWidget(output);
    auto* buttons=new QHBoxLayout;
    for(int i=0;i<3;++i) { scanButtons_[i]=new QPushButton(modeText(Mode(i)),panel); scanButtons_[i]->setObjectName(QString("scan%1").arg(i)); buttons->addWidget(scanButtons_[i]); connect(scanButtons_[i],&QPushButton::clicked,this,[this,i]{startScan(Mode(i));}); }
    right->addLayout(buttons);
    remove_=new QPushButton(tr("Delete last page"),panel); remove_->setObjectName("deleteLast"); cancel_=new QPushButton(tr("Cancel scan"),panel); cancel_->setObjectName("cancelScan");
    retry_=new QPushButton(tr("Retry saving"),panel); retry_->setObjectName("retrySave"); discard_=new QPushButton(tr("Discard unsaved page"),panel); discard_->setObjectName("discardPage");
    for(auto* b:{remove_,cancel_,retry_,discard_}) right->addWidget(b);
    connect(remove_,&QPushButton::clicked,this,&MainWindow::deleteLast);
    connect(cancel_,&QPushButton::clicked,this,[this]{if(state_==State::Scanning){cancelRequested_=true; worker_->cancel(); status(tr("Cancelling…")); updateControls();}});
    connect(retry_,&QPushButton::clicked,this,&MainWindow::savePending);
    connect(discard_,&QPushButton::clicked,this,[this]{pending_={}; state_=State::Ready; showPage(); status(tr("Unsaved page discarded")); finishOrClose();});
    right->addStretch(); splitter->setStretchFactor(0,1); splitter->setStretchFactor(1,0); splitter->setSizes({700,380});
    status_=new QLabel(this); status_->setWordWrap(true); statusBar()->addWidget(status_,1);
}
void MainWindow::restoreSettings() {
    restoring_=true;
    for(int i=0;i<3;++i) dpi_[i]->setValue(settings_.value(QString("dpi/%1").arg(i),300).toInt());
    threshold_->setValue(settings_.value("threshold",128).toInt()); folder_->setText(settings_.value("folder",QDir::homePath()).toString());
    prefix_->setText(settings_.value("prefix","scan_").toString()); digits_->setValue(settings_.value("digits",4).toInt()); next_->setValue(settings_.value("next",1).toInt());
    format_->setCurrentIndex(std::max(0,format_->findData(settings_.value("format","png")))); rotation_->setCurrentIndex(std::clamp(settings_.value("rotation",0).toInt(),0,4)); quality_->setValue(settings_.value("quality",95).toInt());
    crop_=settings_.value("crop").toRectF(); restoreGeometry(settings_.value("geometry").toByteArray());
    restoring_=false; outputChanged();
}
void MainWindow::remember() {
    if(restoring_) return;
    for(int i=0;i<3;++i) settings_.setValue(QString("dpi/%1").arg(i),dpi_[i]->value());
    settings_.setValue("threshold",threshold_->value()); settings_.setValue("folder",folder_->text()); settings_.setValue("prefix",prefix_->text());
    settings_.setValue("digits",digits_->value()); settings_.setValue("next",next_->value()); settings_.setValue("format",format_->currentData());
    settings_.setValue("rotation",rotation_->currentIndex()); settings_.setValue("quality",quality_->value()); settings_.setValue("crop",crop_);
}
void MainWindow::outputChanged() {
    if(restoring_) return;
    // A changed output sequence must never delete a file from an earlier sequence.
    sequence_.reset(next_->value());
    updateNextName();
    remember(); updateControls();
}
void MainWindow::updateNextName() {
    try { nextName_->setText(QFileInfo(pagePath(folder_->text(),prefix_->text(),digits_->value(),next_->value(),format_->currentData().toString())).fileName()); }
    catch(const std::exception&) { nextName_->setText(tr("Invalid output settings")); }
}
void MainWindow::updateControls() {
    const bool ready=state_==State::Ready && !closing_, offline=state_==State::Disconnected && !closing_;
    connect_->setEnabled(offline); scanSettings_->setEnabled(ready || offline); outputSettings_->setEnabled(ready || offline);
    previewButton_->setEnabled(ready); resetCrop_->setEnabled(ready); view_->setCropEditable(ready);
    for(auto* b:scanButtons_) b->setEnabled(ready);
    remove_->setEnabled(ready && !sequence_.lastPath().isEmpty()); cancel_->setEnabled(state_==State::Scanning && !cancelRequested_ && !closing_);
    retry_->setVisible(state_==State::SaveFailed); discard_->setVisible(state_==State::SaveFailed);
    quality_->setEnabled((ready || offline) && format_->currentData().toString()=="jpg");
    previewView_->setEnabled(!preview_.isNull()); pageView_->setEnabled(true);
}
void MainWindow::updateCropLabel() { cropLabel_->setText(tr("%1 × %2 mm").arg(crop_.width(),0,'f',1).arg(crop_.height(),0,'f',1)); }
void MainWindow::status(QString text) { status_->setText(std::move(text)); }
void MainWindow::chooseFolder() {
    choosingFolder_=true;
    const auto path=QFileDialog::getExistingDirectory(this,tr("Destination folder"),folder_->text());
    choosingFolder_=false;
    if(!path.isEmpty()) folder_->setText(path);
}
void MainWindow::connectScanner() {
    if(state_!=State::Disconnected || closing_) return;
    state_=State::Connecting; status(tr("Connecting…")); updateControls();
    QMetaObject::invokeMethod(worker_,&Worker::openScanner,Qt::QueuedConnection);
}
void MainWindow::tick() {
    if(state_==State::Scanning && cancelRequested_) { worker_->cancel(); return; }
    if(state_!=State::Ready || pollPending_ || closing_ || choosingFolder_) return;
    pollPending_=true; QMetaObject::invokeMethod(worker_,&Worker::pollButtons,Qt::QueuedConnection);
}
void MainWindow::startScan(Mode mode,bool preview) {
    if(state_!=State::Ready || closing_) return;
    if(!preview) {
        try {
            pendingNumber_=sequence_.next(); pendingFormat_=format_->currentData().toString(); pendingQuality_=quality_->value();
            pendingPath_=pagePath(folder_->text(),prefix_->text(),digits_->value(),pendingNumber_,pendingFormat_);
            if(!QFileInfo(folder_->text()).isDir()) throw std::runtime_error("Destination folder does not exist");
            if(QFileInfo::exists(pendingPath_)) throw std::runtime_error("Destination file already exists; choose another number");
            if(pendingNumber_>=next_->maximum()) throw std::runtime_error("Page number limit reached");
        } catch(const std::exception& e) { status(QString::fromUtf8(e.what())); return; }
    }
    Request request{mode,dpi_[int(mode)]->value(),threshold_->value(),{crop_.left(),crop_.top(),crop_.right(),crop_.bottom()},preview};
    previewRequest_=preview; cancelRequested_=false; state_=State::Scanning; worker_->arm();
    status(preview?tr("Acquiring preview…"):tr("Scanning %1…").arg(modeText(mode))); updateControls();
    const auto rotation=Rotation(rotation_->currentIndex()); const int number=pendingNumber_;
    QMetaObject::invokeMethod(worker_,[worker=worker_,request,rotation,number]{worker->scan(request,rotation,number);},Qt::QueuedConnection);
}
void MainWindow::onAcquired(QImage image,QString error,bool cancelled) {
    if(cancelRequested_ || cancelled || !error.isEmpty() || image.isNull()) {
        state_=State::Ready; status(cancelRequested_ || cancelled?tr("Scan cancelled"):error.isEmpty()?tr("Empty image"):error); finishOrClose(); return;
    }
    if(previewRequest_) { preview_=std::move(image); state_=State::Ready; showPreview(); status(tr("Preview ready")); finishOrClose(); return; }
    pending_=std::move(image); savePending();
}
void MainWindow::savePending() {
    if(pending_.isNull() || (state_!=State::Scanning && state_!=State::SaveFailed)) return;
    state_=State::Saving; status(tr("Saving %1…").arg(QFileInfo(pendingPath_).fileName())); updateControls();
    QMetaObject::invokeMethod(worker_,[worker=worker_,image=pending_,path=pendingPath_,format=pendingFormat_,quality=pendingQuality_]{worker->save(image,path,format,quality);},Qt::QueuedConnection);
}
void MainWindow::onSaved(QString error) {
    if(!error.isEmpty()) {
        state_=State::SaveFailed; view_->showImage(pending_,false,{},{}); info_->setText(tr("Unsaved page — %1").arg(QFileInfo(pendingPath_).fileName())); status(error); finishOrClose(); return;
    }
    page_=std::move(pending_); pending_={};
    const auto file=QFileInfo(pendingPath_); pageInfo_=tr("%1  |  %2 × %3 px  |  %4 dpi  |  %5 KiB").arg(file.fileName()).arg(page_.width()).arg(page_.height()).arg(qRound(page_.dotsPerMeterX()*0.0254)).arg(file.size()/1024);
    sequence_.saved(pendingPath_,pendingNumber_);
    { const QSignalBlocker blocker(next_); next_->setValue(sequence_.next()); }
    updateNextName();
    state_=State::Ready; showPage(); status(tr("Saved %1").arg(file.fileName())); remember(); settings_.sync(); finishOrClose();
}
void MainWindow::deleteLast() {
    if(state_!=State::Ready || sequence_.lastPath().isEmpty() || closing_) return;
    state_=State::Removing; status(tr("Deleting last page…")); updateControls();
    QMetaObject::invokeMethod(worker_,[worker=worker_,path=sequence_.lastPath()]{worker->remove(path);},Qt::QueuedConnection);
}
void MainWindow::onRemoved(QString error) {
    if(error.isEmpty()) {
        sequence_.deleted();
        { const QSignalBlocker blocker(next_); next_->setValue(sequence_.next()); }
        updateNextName(); page_={}; pageInfo_.clear(); showPage(); remember(); settings_.sync(); status(tr("Last page deleted"));
    }
    else status(error);
    state_=State::Ready; finishOrClose();
}
void MainWindow::showPreview() { if(preview_.isNull()) return; view_->showImage(preview_,true,bounds_,crop_); info_->setText(tr("Full-platen preview — 100 dpi")); }
void MainWindow::showPage() { if(state_==State::SaveFailed) {view_->showImage(pending_,false,{},{}); info_->setText(tr("Unsaved page"));} else { view_->showImage(page_,false,{},{}); info_->setText(pageInfo_); } }
void MainWindow::finishOrClose() {
    updateControls();
    if(!closing_ || shutdownStarted_) return;
    if(state_==State::SaveFailed) { closing_=false; updateControls(); status(tr("Saving failed. Retry or discard the unsaved page before closing.")); return; }
    if(state_!=State::Ready && state_!=State::Disconnected) return;
    shutdownStarted_=true; timer_.stop(); status(tr("Closing scanner…"));
    QMetaObject::invokeMethod(worker_,&Worker::shutdown,Qt::QueuedConnection);
}
void MainWindow::closeEvent(QCloseEvent* e) {
    if(shutdownComplete_) { settings_.setValue("geometry",saveGeometry()); remember(); settings_.sync(); e->accept(); return; }
    e->ignore();
    if(state_==State::SaveFailed) { status(tr("Retry or discard the unsaved page before closing.")); return; }
    closing_=true;
    if(state_==State::Scanning) {cancelRequested_=true; worker_->cancel(); status(tr("Cancelling before closing…"));}
    finishOrClose();
}
}
