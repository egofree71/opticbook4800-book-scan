// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Exercises the real GUI workflow against the isolated simulation backend.
 */
#include "MainWindow.h"
#include "Appearance.h"
#include "UnixSignals.h"
#include <array>
#include <atomic>
#include <csignal>
#include <cstring>
#include <chrono>
#include <thread>
#include <limits>
#include <cmath>
#include <sys/stat.h>
#include <unistd.h>
#include <QApplication>
#include <QAction>
#include <QToolBar>
#include <QToolButton>
#include <QComboBox>
#include <QCheckBox>
#include <QStandardItemModel>
#include <QRadioButton>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QAbstractButton>
#include <QFileDialog>
#include <QImageReader>
#include <QImageWriter>
#include <QLineEdit>
#include <QLockFile>
#include <QProcess>
#include <QListWidget>
#include <QStackedWidget>
#include <QLabel>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QWheelEvent>
#include <iostream>
#include <functional>
#include <stdexcept>

namespace {
// Test-only extension of the simulated busy status. Keep the real SANE calls,
// but hold the GUI interlock past simulated HOME (which takes no wall time).
std::atomic<bool> holdBusy{false}, failDisarm{false}, legacyColdArm{false}, failOpening{false};
std::atomic<int> scanStarts{0}, discoveryCalls{0}, openAttempts{0}, saneExits{0};
std::atomic<bool> missingBackend{false}, deferOpeningFailure{false},
    openingFailureWaiting{false}, releaseOpeningFailure{false};
std::atomic<int> busyReads{0}, buttonReads{0}, previewRequests{0};
std::atomic<bool> panelFault{false}, holdPanelFault{false}, panelFaultWaiting{false};
std::atomic<int> panelFailures{0};
std::atomic<int> adaptiveSets{0}, thresholdSets{0}, lastAdaptive{-1}, lastThreshold{-1};
std::atomic<int> armAttempts{0}, disarmAttempts{0}, armSuccess{0}, coldArmFailures{0};
std::atomic<int> busyArmRemaining{0}, standbyGets{0};
std::atomic<bool> mismatchOnNextStart{false}, mismatchNextParameters{false};
// Test-only barrier: keep Scanner inside a successful simulated start until
// the GUI has removed the prepared output directory. Bound failure cleanup.
std::atomic<bool> holdStartReturn{false}, startReturnWaiting{false}, startGateTimedOut{false};
struct StartReturnGate {
    StartReturnGate() { holdStartReturn = true; }
    ~StartReturnGate() { holdStartReturn = false; }
};
}
// Global enumeration is never needed by this dedicated frontend. Refuse it
// even in a regression, rather than accidentally probing installed backends.
extern "C" SANE_Status __wrap_sane_get_devices(const SANE_Device***, SANE_Bool) {
    ++discoveryCalls;
    return SANE_STATUS_INVAL;
}
extern "C" SANE_Status __real_sane_open(SANE_String_Const, SANE_Handle*);
extern "C" SANE_Status __wrap_sane_open(SANE_String_Const name, SANE_Handle* handle) {
    ++openAttempts;
    // Inject the dll loader's missing-library result without allowing fallback
    // to an installed hardware backend on a developer's machine.
    if (missingBackend || !name || std::strcmp(name,"opticbook4800")!=0)
        return SANE_STATUS_INVAL;
    return __real_sane_open(name,handle);
}
extern "C" void __real_sane_exit();
extern "C" void __wrap_sane_exit() {
    __real_sane_exit();
    ++saneExits;
}
extern "C" SANE_Status __real_sane_start(SANE_Handle);
extern "C" SANE_Status __wrap_sane_start(SANE_Handle handle) {
    ++scanStarts;
    const auto status = __real_sane_start(handle);
    if (status == SANE_STATUS_GOOD && mismatchOnNextStart.exchange(false))
        mismatchNextParameters = true;
    if (status == SANE_STATUS_GOOD && holdStartReturn) {
        startReturnWaiting = true;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (holdStartReturn && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (holdStartReturn) startGateTimedOut = true;
        startReturnWaiting = false;
    }
    return status;
}
extern "C" SANE_Status __real_sane_get_parameters(SANE_Handle, SANE_Parameters*);
extern "C" SANE_Status __wrap_sane_get_parameters(SANE_Handle handle, SANE_Parameters* parameters) {
    const auto status = __real_sane_get_parameters(handle, parameters);
    if (status == SANE_STATUS_GOOD && mismatchNextParameters.exchange(false))
        ++parameters->pixels_per_line; // Alter metadata only, after the real simulated start.
    return status;
}
extern "C" SANE_Status __real_sane_control_option(SANE_Handle, SANE_Int, SANE_Action, void*, SANE_Int*);
extern "C" SANE_Status __wrap_sane_control_option(SANE_Handle handle, SANE_Int index,
                                                SANE_Action action, void* value, SANE_Int* info) {
    // Inject opening/standby failures before I/O; successful attempts still
    // exercise the real scanner adapter and simulated controller.
    const auto* d=index>0 ? sane_get_option_descriptor(handle,index) : nullptr;
    if(d && d->name && std::strcmp(d->name,"scan-busy")==0 &&
       action==SANE_ACTION_GET_VALUE && failOpening.exchange(false)) {
        if (deferOpeningFailure) {
            // Hold an already queued opening until the offline JPEG dialog is
            // active. A bounded wait also permits cleanup if the test fails.
            openingFailureWaiting=true;
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while (!releaseOpeningFailure && std::chrono::steady_clock::now()<deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return SANE_STATUS_ACCESS_DENIED;
    }
    const bool arming=d && d->name && std::strcmp(d->name,"standby-arm")==0;
    const bool disarming=d && d->name && std::strcmp(d->name,"standby-disarm")==0;
    if (arming || disarming) {
        if (action==SANE_ACTION_GET_VALUE) ++standbyGets;
        if (action==SANE_ACTION_SET_VALUE) {
            if(value!=nullptr) return SANE_STATUS_INVAL;
            auto& attempts=arming ? armAttempts : disarmAttempts;
            ++attempts;
            if (disarming && failDisarm.exchange(false)) return SANE_STATUS_IO_ERROR;
            if (arming && legacyColdArm.load()) {
                ++coldArmFailures;
                return SANE_STATUS_UNSUPPORTED;
            }
            if (arming && busyArmRemaining.load()>0) {
                --busyArmRemaining;
                return SANE_STATUS_DEVICE_BUSY;
            }
            const auto rc=__real_sane_control_option(handle,index,action,value,info);
            if(arming && rc==SANE_STATUS_GOOD) ++armSuccess;
            if(arming && rc==SANE_STATUS_UNSUPPORTED) ++coldArmFailures;
            return rc;
        }
    }
    if(d && d->name && action==SANE_ACTION_GET_VALUE && std::strncmp(d->name,"button-",7)==0) {
        ++buttonReads;
        if(panelFault) {
            panelFaultWaiting=true;
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
            while(holdPanelFault && std::chrono::steady_clock::now()<deadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            ++panelFailures;
            return SANE_STATUS_IO_ERROR;
        }
    }
    const auto status = __real_sane_control_option(handle, index, action, value, info);
    if (status == SANE_STATUS_GOOD && action == SANE_ACTION_SET_VALUE && value && index > 0) {
        const auto* descriptor=sane_get_option_descriptor(handle,index);
        if(descriptor && descriptor->name) {
            if(std::strcmp(descriptor->name,"preview")==0 && *static_cast<SANE_Word*>(value)==SANE_TRUE) {
                ++previewRequests;
            } else if(std::strcmp(descriptor->name,"adaptive-threshold")==0) {
                lastAdaptive=*static_cast<SANE_Word*>(value); ++adaptiveSets;
            } else if(std::strcmp(descriptor->name,"threshold")==0) {
                lastThreshold=*static_cast<SANE_Word*>(value); ++thresholdSets;
            }
        }
    }
    if (status == SANE_STATUS_GOOD && action == SANE_ACTION_GET_VALUE && value && index > 0) {
        const auto* descriptor = sane_get_option_descriptor(handle, index);
        if (descriptor && descriptor->name) {
            if (std::strcmp(descriptor->name, "scan-busy") == 0) {
                if (holdBusy.load()) *static_cast<SANE_Word*>(value) = SANE_TRUE;
                ++busyReads;
            }
        }
    }
    return status;
}

void require(bool condition,const char* message) { if(!condition) throw std::runtime_error(message); }
void until(const std::function<bool()>& predicate,const char* message,int timeout=15000) {
    QElapsedTimer timer; timer.start();
    while(!predicate() && timer.elapsed()<timeout) QTest::qWait(20);
    require(predicate(),message);
}
template<class T> T* widget(book::MainWindow& window,const char* name) {
    auto* child=window.findChild<T*>(name); require(child,"Missing test widget"); return child;
}
QToolButton* toolbarButton(book::MainWindow& window, const char* name) {
    auto* toolbar = widget<QToolBar>(window, "mainToolbar");
    auto* action = widget<QAction>(window, name);
    auto* button = qobject_cast<QToolButton*>(toolbar->widgetForAction(action));
    require(button && button->defaultAction() == action, "Missing toolbar button");
    return button;
}

void checkFooterAlignment(book::MainWindow& window, QLabel* info) {
    // The design aligns the footer text with the visible first toolbar icon,
    // not with a hard-coded window margin or the tool button's border.
    const auto* button = toolbarButton(window, "zoomIn");
    const auto pixmap = button->icon().pixmap(button->iconSize(), button->devicePixelRatioF(), QIcon::Normal);
    const auto artwork = pixmap.toImage();
    int firstInk = artwork.width();
    for (int y = 0; y < artwork.height(); ++y)
        for (int x = 0; x < firstInk; ++x)
            if (qAlpha(artwork.pixel(x, y)) >= 128) firstInk = x;
    require(firstInk < artwork.width(), "Missing visible zoom icon artwork");
    const double dpr = pixmap.devicePixelRatio();
    const double iconLeft = button->mapTo(&window, QPoint(0, 0)).x() +
        (button->width() - artwork.width() / dpr) / 2.0 + firstInk / dpr;
    const int textLeft = info->mapTo(&window, info->contentsRect().topLeft()).x();
    // Integer widget placement and rasterized artwork can round in opposite
    // directions. Allow one logical pixel, not a theme-specific absolute inset.
    require(std::abs(textLeft - iconLeft) <= 1.0, "Footer is not aligned with the first toolbar icon");
}

void testStartupSignals(const QTemporaryDir& dir) {
    // Launch the actual executable only in the simulation suite. Both
    // startup failures precede construction of MainWindow or any SANE call.
    const auto config=dir.filePath("config");
    const auto appConfig=QDir(config).filePath("OpticBook4800/OpticBook4800BookScan");
    require(QDir().mkpath(appConfig),"Startup lock directory fixture");
    QLockFile lock(QDir(appConfig).filePath("instance.lock"));
    require(lock.tryLock(0),"Startup instance lock fixture");
    const auto blocked=dir.filePath("not-a-directory");
    QFile blocker(blocked);
    require(blocker.open(QIODevice::WriteOnly),"Startup config failure fixture");
    blocker.close();
    for(const auto& configRoot:{config,blocked}) {
        for(int signal:{SIGINT,SIGTERM,SIGHUP}) {
            QProcess child;
            auto env=QProcessEnvironment::systemEnvironment();
            env.insert("XDG_CONFIG_HOME",configRoot);
            child.setProcessEnvironment(env);
            child.start(QCoreApplication::applicationDirPath()+"/opticbook4800-book-scan",QStringList{});
            require(child.waitForStarted(2000),"Start application for signal test");
            QTest::qWait(350);
            require(child.state()==QProcess::Running,"Startup dialog did not stay open");
            require(::kill(child.processId(),signal)==0,"Send startup termination signal");
            if(!child.waitForFinished(2000)) {
                child.kill();
                child.waitForFinished(2000);
                throw std::runtime_error("Startup dialog ignored termination signal");
            }
            require(child.exitStatus()==QProcess::NormalExit && child.exitCode()==1,
                    "Startup error did not close through its normal exit path");
        }
    }
    std::cout<<"All three termination signals closed both startup dialogs\n";
}

void testCropRestoration() {
    missingBackend=true;
    const qreal nan=std::numeric_limits<qreal>::quiet_NaN();
    const qreal inf=std::numeric_limits<qreal>::infinity();
    const qreal max=std::numeric_limits<qreal>::max();
    const QRectF full(0,0,qRound(215.9*65536)/65536.0,qRound(297.18*65536)/65536.0);
    const QRectF precise(1.123456,2.234567,30.345678,40.456789);
    for(const auto& crop:{QRectF(nan,2,30,40),QRectF(1,inf,30,40),QRectF(1,2,inf,40),
                         QRectF(max,2,max,40),QRectF(1,2,-30,40),QRectF(500,500,30,40),precise}) {
        QSettings().setValue("crop",crop);
        book::MainWindow session;
        QSignalSpy closed(&session,&book::MainWindow::exitRequested);
        auto* view=widget<book::ImageView>(session,"imageView");
        const auto expected=crop==precise ? precise : full;
        require(QSettings().value("crop").toRectF()==expected,"Invalid crop was not repaired or valid precision was lost");
        require(widget<QAction>(session,"selectEntirePlaten")->isEnabled()==(expected!=full),
                "Restored crop action eligibility");
        require(!view->grab().isNull() && !widget<QLabel>(session,"imageInfo")->text().contains("nan",Qt::CaseInsensitive),
                "Restored crop did not render");
        session.close();
        until([&]{return !closed.isEmpty();},"Crop restoration session did not close");
    }
    require(scanStarts==0,"Crop restoration started an acquisition");
    std::cout<<"Invalid crop restoration and valid precision passed\n";
}

// Restore a real published fixture without any simulation driver or scanner.
void testPageRestoration(const QString& output) {
    missingBackend=true;
    const QRectF savedCrop(1,2,30,40), otherCrop(3,4,50,60);
    const auto path=QDir(output).filePath("scan_0001.png");
    QImage image(23,31,QImage::Format_RGB888);
    image.fill(Qt::white); image.setPixelColor(0,0,Qt::red);
    image.setDotsPerMeterX(11811); image.setDotsPerMeterY(11811);
    book::savePage(image,path,"png",95);
    QVariantMap record{{"path",path},{"folder",output},{"prefix","scan_"},{"format","png"},
        {"crop",savedCrop},{"identity","obsolete metadata"}};
    // The worker only publishes a resume record when legacy fields actually
    // need migration; a current record must not trigger another settings sync.
    {
        book::Worker worker;
        QSignalSpy changes(&worker,&book::Worker::resumeRecordChanged);
        QSignalSpy restored(&worker,&book::Worker::restored);
        auto legacy=record;
        legacy["quality"]=95;
        legacy["compression"]=1;
        worker.restorePage(legacy);
        require(changes.size()==1 && restored.size()==1 &&
                !qvariant_cast<QImage>(restored.at(0).at(0)).isNull(),"Legacy migration did not restore");
        auto current=record;
        current.remove("identity");
        require(changes.at(0).at(0).toMap()==current,"Legacy migration did not remove obsolete fields");
        changes.clear(); restored.clear();
        worker.restorePage(current);
        require(changes.isEmpty() && restored.size()==1 &&
                !qvariant_cast<QImage>(restored.at(0).at(0)).isNull(),"Current record was re-emitted or not restored");
    }
    const auto configure=[&](const QVariantMap& r, const QString& folder, const QString& prefix, const QString& format){
        QSettings s;
        s.setValue("folder",folder); s.setValue("prefix",prefix); s.setValue("format",format);
        s.setValue("crop",otherCrop); s.setValue("lastSavedPage",r); s.sync();
    };
    const auto close=[&](book::MainWindow& window){
        QSignalSpy closed(&window,&book::MainWindow::exitRequested);
        window.close(); until([&]{return !closed.isEmpty();},"Restoration window did not close");
    };
    const auto verify=[&](book::MainWindow& window,bool restored){
        until([&]{return toolbarButton(window,"about")->isEnabled();},"Restoration did not settle");
        require(toolbarButton(window,"deleteLast")->isEnabled()==restored &&
                toolbarButton(window,"rotate0")->isEnabled()==restored &&
                toolbarButton(window,"zoomIn")->isEnabled()==restored &&
                QSettings().value("crop").toRectF()==(restored?savedCrop:otherCrop),
                "Restoration controls or crop incorrect");
        const auto info=widget<QLabel>(window,"imageInfo")->text();
        require(restored ? info.contains("scan_0001.png") : info.startsWith("Scan area: "),
                "Incorrect restored view");
        require(!toolbarButton(window,"scan0")->isEnabled(),"Offline scan enabled");
    };
    // A different series, missing record, or invalid record retains the normal crop.
    const auto fallback=[&](const QVariantMap& r,const QString& folder,const QString& prefix,const QString& format){
        configure(r,folder,prefix,format);
        book::MainWindow window; verify(window,false); close(window);
    };
    fallback({},output,"scan_","png");
    fallback(record,output,"other_","png");
    fallback(record,output,"scan_","jpg");
    fallback(record,QDir(output).filePath("other"),"scan_","png");
    auto invalid=record; invalid["crop"]=QRectF(500,500,30,40);
    fallback(invalid,output,"scan_","png");
    // Changing output during a session invalidates file actions, not its display.
    configure(record,output,"scan_","png");
    {
        book::MainWindow window; verify(window,true);
        widget<QLineEdit>(window,"outputPrefix")->setText("other_");
        require(!toolbarButton(window,"deleteLast")->isEnabled() &&
                widget<QLabel>(window,"imageInfo")->text().contains("scan_0001.png"),
                "Output change replaced restored image or retained eligibility");
        widget<QLineEdit>(window,"outputPrefix")->setText("scan_");
        require(!toolbarButton(window,"deleteLast")->isEnabled(),"Output edit restored eligibility in-session");
        close(window);
    }
    // Manual rotation preserves the record and the physical crop; restart again.
    {
        book::MainWindow window; verify(window,true);
        auto* rotate=toolbarButton(window,"rotate1"); rotate->click();
        until([&]{return rotate->isEnabled();},"Restored rotation did not settle");
        require(!window.findChild<QMessageBox*>("operationError") && QImage(path).size()==QSize(31,23),
                "Restored rotation did not update the file");
        record=QSettings().value("lastSavedPage").toMap();
        require(!record.contains("identity") && record.value("crop").toRectF()==savedCrop,
                "Obsolete identity retained or rotation changed crop");
        close(window);
    }
    {
        book::MainWindow window; verify(window,true);
        auto* remove=toolbarButton(window,"deleteLast"); remove->click();
        until([&]{return toolbarButton(window,"about")->isEnabled();},"Restored deletion did not settle");
        require(!QFile::exists(path) && !QSettings().contains("lastSavedPage") && !remove->isEnabled(),
                "Restored deletion did not clear record");
        close(window);
    }
    fallback(record,output,"scan_","png"); // Missing file.
    // Retouching a file between sessions must not prevent restoration.
    QImage replacement(13,17,QImage::Format_RGB888); replacement.fill(Qt::blue);
    book::savePage(replacement,path,"png",95);
    record["identity"]="obsolete metadata";
    configure(record,output,"scan_","png");
    {
        book::MainWindow window; verify(window,true);
        auto* rotate=toolbarButton(window,"rotate1");
        // Rotation intentionally uses the cached pixels, without decoding again.
        book::replacePage(image,path,"png",95);
        rotate->click();
        until([&]{return rotate->isEnabled();},"Cached rotation did not settle");
        require(!window.findChild<QMessageBox*>("operationError") &&
                QImage(path).size()==QSize(17,13) && QImage(path).pixelColor(0,0)==QColor(Qt::blue),
                "Rotation did not use the restored cached pixels");
        close(window);
    }
    // Non-regular targets are refused even when the page is already loaded.
    configure(record,output,"scan_","png");
    {
        book::MainWindow window; verify(window,true);
        const auto other=QDir(output).filePath("other.png");
        require(QFile::rename(path,other) && QFile::link(other,path),"Restored symlink fixture");
        for(const auto* command:{"rotate1","deleteLast"}) {
            toolbarButton(window,command)->click();
            until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Symlink target not refused");
            window.findChild<QMessageBox*>("operationError")->accept();
            until([&]{return toolbarButton(window,"about")->isEnabled() &&
                              !window.findChild<QMessageBox*>("operationError");},"Error dialog did not settle");
            require(QFileInfo(path).isSymLink() && QImage(other).size()==QSize(17,13),"Symlink target was modified");
        }
        close(window);
        fallback(record,output,"scan_","png");
        require(QFile::remove(path) && QFile::rename(other,path),"Restore regular fixture");
    }
    // Unreadable contents fall back without scanning.
    QFile bad(path); require(bad.open(QIODevice::WriteOnly|QIODevice::Truncate),"Invalid image fixture");
    require(bad.write("not a PNG")==9,"Invalid image write"); bad.close();
    fallback(record,output,"scan_","png");
    // Rotations must use live encoder preferences, not the original save or
    // the preferences present when the window was opened.
    const auto checkEncoder=[&](const QString& format){
        const auto target=QDir(output).filePath("scan_0001."+format);
        QImage source(256,384,QImage::Format_RGB888);
        for(int y=0;y<source.height();++y)
            for(int x=0;x<source.width();++x)
                source.setPixelColor(x,y,QColor((x*17+y*13)%256,(x*3+y*7)%256,(x*11+y*5)%256));
        book::savePage(source,target,format,95,1);
        auto pixels=book::loadSavedPage(target,format);
        require(!pixels.isNull(),"Encoder fixture could not be decoded");
        book::rotateImage(pixels,90);
        const auto expected=QDir(output).filePath("expected."+format);
        const auto old=QDir(output).filePath("old."+format);
        book::savePage(pixels,expected,format,20,0);
        book::savePage(pixels,old,format,95,1);
        require(QFileInfo(expected).size()!=QFileInfo(old).size(),"Encoder fixture does not distinguish settings");
        QVariantMap r{{"path",target},{"folder",output},{"prefix","scan_"},{"format",format},
            {"crop",savedCrop},{"identity","obsolete metadata"},{"quality",95},{"compression",1}};
        configure(r,output,"scan_",format);
        QSettings().setValue("quality",60);
        QSettings().setValue("tiffCompression",1);
        book::MainWindow window;
        auto* rotate=toolbarButton(window,"rotate1");
        until([&]{return rotate->isEnabled();},"Encoder fixture was not restored");
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=window.findChild<QDialog*>("formatSettingsDialog");
            if(!dialog) return;
            if(format=="jpg") dialog->findChild<QSpinBox*>("preferenceQuality")->setValue(20);
            else dialog->findChild<QCheckBox*>("tiffCompression")->setChecked(false);
            dialog->accept();
        });
        widget<QPushButton>(window,"formatSettings")->click();
        rotate->click();
        until([&]{return rotate->isEnabled();},"Encoder rotation did not settle");
        require(!window.findChild<QMessageBox*>("operationError") &&
                QFileInfo(target).size()==QFileInfo(expected).size() && QImage(target)==QImage(expected),
                "Rotation did not use current encoder settings");
        const auto updated=QSettings().value("lastSavedPage").toMap();
        require(!updated.contains("identity") && !updated.contains("quality") && !updated.contains("compression"),"Obsolete encoder fields persisted");
        close(window);
    };
    checkEncoder("jpg");
    const auto encoders=QImageWriter::supportedImageFormats();
    if(encoders.contains("tif") || encoders.contains("tiff")) checkEncoder("tif");
    require(scanStarts==0,"Page restoration started an acquisition");
    std::cout<<"Offline page restoration, fallback, rotation, deletion and path checks passed\n";
}

int main(int argc,char** argv) try {
    // A separate simulation state directory is mandatory. Never run this test on hardware.
    require(qEnvironmentVariableIsSet("OPTICBOOK4800_SIM_STATE_DIR"),"Simulation state directory required");
    book::initializePagePermissions();
    book::UnixSignals termination;
    QApplication app(argc,argv);
    book::applyDefaultAppearance(app);
    QCoreApplication::setOrganizationName("OpticBook4800Test"); QCoreApplication::setApplicationName("GuiSmoke");
    QCoreApplication::setApplicationVersion("9.8.7");
    QTemporaryDir dir; require(dir.isValid(),"Temporary directory");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
    const auto output=dir.filePath("pages"); require(QDir().mkpath(output),"Output directory");
    // Synthetic persisted crop and odd-page rotation. A legacy next-number
    // setting must be ignored by automatic directory discovery.
    {
        QSettings settings;
        settings.setValue("folder",output);
        // Gated transfer and large-save fixtures need full-area pixels from
        // the first scan, without an additional preview acquisition.
        const auto args=app.arguments();
        if (!args.contains("--signal-scan") && !args.contains("--close-save") &&
            !args.contains("--progressive") && !args.contains("--progressive-fault") &&
            !args.contains("--progressive-quarter"))
            settings.setValue("crop",QRectF(1,2,30,40));
        if(args.contains("--progressive")) {
            // White received pixels make the preview correction observable before EOF.
            settings.setValue("tone/version",2);
            settings.setValue("color/gamma",100);
            settings.setValue("color/brightness",100);
            settings.setValue("color/contrast",0);
            settings.setValue("color/saturation",0);
        }
        if(args.contains("--minimum-crop")) settings.setValue("crop",QRectF(210,290,2,3));
        settings.setValue("rotation",4);
        settings.setValue("next",99);
        if(args.contains("--legacy-threshold")) settings.setValue("threshold",110);
        if(args.contains("--legacy-default-threshold")) settings.setValue("threshold",128);
        if(args.contains("--persisted-automatic")) {
            settings.setValue("adaptiveThreshold",true);
            settings.setValue("threshold",110);
        }
        if(args.contains("--persisted-manual")) {
            settings.setValue("adaptiveThreshold",false);
            settings.setValue("threshold",128);
        }
        if(args.contains("--standby-lifecycle")) {
            settings.setValue("automaticStandby",false); // Obsolete opt-out must not disable the fixed policy.
            busyArmRemaining.store(1);
        }
        if(args.contains("--legacy-tone") || args.contains("--persisted-tone")) {
            settings.setValue("color/gamma",args.contains("--legacy-tone")?175:400);
            settings.setValue("color/brightness",-20);
            settings.setValue("color/contrast",50);
            settings.setValue("color/saturation",25);
            settings.setValue("gray/gamma",args.contains("--legacy-tone")?150:1);
            settings.setValue("gray/brightness",-10);
            settings.setValue("gray/contrast",20);
            settings.setValue("threshold",111);
            settings.setValue("adaptiveThreshold",false);
            settings.setValue("digits",6);
            if(args.contains("--persisted-tone")) {
                settings.setValue("tone/version",2);
                settings.setValue("tone/noticePending",true);
            }
        }
        settings.sync();
    }
    app.setQuitOnLastWindowClosed(false);
    const auto args=app.arguments();
    if(args.contains("--startup-signals")) {
        testStartupSignals(dir);
        return 0;
    }
    if(args.contains("--restore-crop")) {
        testCropRestoration();
        return 0;
    }
    if(args.contains("--restore-page")) {
        testPageRestoration(output);
        return 0;
    }
    if(args.contains("--resume-session")) {
        auto runSession=[&](int number,const QImage& previous){
            book::MainWindow session;
            QSignalSpy closed(&session,&book::MainWindow::exitRequested);
            auto* scan=toolbarButton(session,"scan0");
            auto* refresh=toolbarButton(session,"acquirePreview");
            auto* removeLast=toolbarButton(session,"deleteLast");
            auto* cancelScan=widget<QPushButton>(session,"cancelScan");
            auto* footer=widget<QLabel>(session,"imageInfo");
            const auto fileAt=[&](int n){return QDir(output).filePath(QString("scan_%1.png").arg(n,4,10,QChar('0')));};
            const auto nextNumber=[&]{return book::discoverNextNumber(output,"scan_","png");};
            const int before=previewRequests.load();
            until([&]{return scan->isEnabled();},"Session startup failed");
            const bool resumed=!previous.isNull();
            require(previewRequests==before &&
                    (resumed ? footer->text().contains(QFileInfo(fileAt(number-1)).fileName()) :
                               footer->text()=="Scan area: 30.0 × 40.0 mm") &&
                    QSettings().value("crop").toRectF()==QRectF(1,2,30,40) && nextNumber()==number &&
                    widget<QComboBox>(session,"rotation")->currentIndex()==4 && removeLast->isEnabled()==resumed,
                    "Session did not restore page, crop, rotation or number");
            if(!resumed) {
                refresh->click(); until([&]{return scan->isEnabled();},"Session refresh failed");
                require(QSettings().value("crop").toRectF()==QRectF(1,2,30,40) && nextNumber()==number,
                        "Session refresh changed crop or number");
            }
            scan->click(); cancelScan->click();
            until([&]{return scan->isEnabled();},"Session cancellation failed");
            require(nextNumber()==number,"Cancellation advanced sequence");
            scan->click();
            if(!previous.isNull()) {
                // After the worker has frozen the number, make the destination
                // temporarily unavailable without altering the existing page.
                until([&]{return footer->text().contains(QFileInfo(fileAt(number)).fileName());},
                      "Session destination was not prepared");
                const auto parked=dir.filePath("parked-pages");
                require(QDir().rename(output,parked),"Session save-failure fixture");
                until([&]{return session.findChild<QMessageBox*>("operationError")!=nullptr;},"Session save failure not reported");
                require(QDir().rename(parked,output) && nextNumber()==number && QImage(fileAt(number-1))==previous,
                        "Failed save changed numbering or preceding page");
                session.findChild<QMessageBox*>("operationError")->accept();
                require(!scan->isEnabled(),"Save failure released scan commands");
                widget<QPushButton>(session,"retrySave")->click();
            }
            until([&]{return scan->isEnabled() && nextNumber()==number+1;},"Session page not saved");
            const QImage page(fileAt(number));
            require(!page.isNull() && page.size()==QSize(354,472),"Session crop not used");
            const auto record=QSettings().value("lastSavedPage").toMap();
            require(record.value("path").toString()==fileAt(number) &&
                    record.value("crop").toRectF()==QRectF(1,2,30,40) &&
                    !record.contains("identity") &&
                    QSettings().value("folder").toString()==output &&
                    !record.contains("quality") && !record.contains("compression"),
                    "Successful acquisition did not persist its page and crop");
            if(!previous.isNull()) {
                require(previewRequests==before,"Resumed scan required an extra preview");
                require(page==previous.transformed(QTransform().rotate(180)) && page!=previous &&
                        QImage(fileAt(number-1))==previous,"Rotation did not resume from actual file parity");
                removeLast->click(); until([&]{return scan->isEnabled() && nextNumber()==number;},"Session deletion failed");
                scan->click(); until([&]{return scan->isEnabled() && nextNumber()==number+1;},"Session rescan failed");
                require(QImage(fileAt(number))==page,"Deletion/rescan changed rotation");
            }
            if(resumed) {
                refresh->click(); until([&]{return scan->isEnabled();},"Resumed session preview failed");
                require(QSettings().value("crop").toRectF()==QRectF(1,2,30,40) &&
                        nextNumber()==number+1,"Preview changed resumed crop or number");
            }
            session.close(); until([&]{return !closed.isEmpty();},"Session did not close");
            require(closed.at(0).at(0).toInt()==0,"Session shutdown error");
            return page;
        };
        const auto first=runSession(1,{});
        runSession(2,first);
        std::cout<<"Session restart, crop, alternating rotation, save retry and deletion passed\n";
        return 0;
    }
    failDisarm.store(args.contains("--standby-disarm-fault"));
    const bool offlineDialogClose=args.contains("--close-about") || args.contains("--close-jpeg") ||
        args.contains("--close-tiff") || args.contains("--close-folder");
    const bool destroyVisible = args.contains("--destroy-visible");
    missingBackend.store(args.contains("--startup-no-backend") || offlineDialogClose || destroyVisible);
    deferOpeningFailure.store(args.contains("--startup-dialog-error"));
    failOpening.store(args.contains("--startup-open-error") || deferOpeningFailure);
    legacyColdArm.store(args.contains("--standby-legacy-cold"));
    const book::StandbyTiming timing = (args.contains("--standby-lifecycle") ||
        args.contains("--standby-legacy-cold") || args.contains("--late-cycle-error")) ?
        book::StandbyTiming{std::chrono::seconds(3),std::chrono::milliseconds(350)} :
        book::StandbyTiming{};
    book::MainWindow window(timing);
    termination.watch(window);
    QSignalSpy exit(&window, &book::MainWindow::exitRequested);
    require(window.isVisible(), "Main window should be visible before opening completes");
    for (auto* button : window.findChildren<QPushButton*>())
        require(button->text() != "Connect scanner", "Connection button still present");
    auto* color=toolbarButton(window,"scan0"); auto* gray=toolbarButton(window,"scan1"); auto* bw=toolbarButton(window,"scan2");
    auto* preview=toolbarButton(window,"acquirePreview"); auto* remove=toolbarButton(window,"deleteLast");
    auto* cancel=widget<QPushButton>(window,"cancelScan"); auto* retry=widget<QPushButton>(window,"retrySave");
    require(!window.findChild<QSpinBox*>("nextNumber"),"Manual number field still present"); auto* folder=widget<QLineEdit>(window,"outputFolder");
    auto* prefix=widget<QLineEdit>(window,"outputPrefix");
    auto* format=widget<QComboBox>(window,"outputFormat");
    auto next=[&]{return book::discoverNextNumber(folder->text(),prefix->text(),format->currentData().toString());};
    const auto expectedAdaptive=qgetenv("OPTICBOOK_TEST_ADAPTIVE");
    bool adaptiveSupported=false;
    auto* activity=widget<QWidget>(window,"activitySpinner");
    auto* animation=activity->findChild<QTimer*>();
    require(animation && activity->size()==QSize(64,64) &&
            activity->testAttribute(Qt::WA_TransparentForMouseEvents), "Incorrect spinner geometry or input policy");
    auto spinnerActive=[&]{return activity->isVisible() && animation->isActive();};
    auto spinnerIdle=[&]{return !activity->isVisible() && !animation->isActive();};
    auto* info=widget<QLabel>(window,"imageInfo");
    // Inspect painted pixels, not only QLabel::text(): a clipped underscore
    // can survive in the string while being invisible in the footer.
    const auto initialInfo=info->text();
    info->setText("___");
    const auto underscores=info->grab().toImage();
    info->setText("   ");
    const auto blankFooter=info->grab().toImage();
    info->setText(initialInfo);
    require(!underscores.isNull() && underscores.size()==blankFooter.size() &&
            underscores!=blankFooter, "Footer underscores are not rendered");
    auto* imageView=widget<book::ImageView>(window,"imageView");
    auto isPreview=[&]{return info->text().startsWith("Scan area: ");};
    auto selectedCrop=[&]{return QSettings().value("crop").toRectF();};
    auto* colorDpi=widget<QComboBox>(window,"dpi0");
    auto* resolutionGroup=qobject_cast<QGroupBox*>(colorDpi->parentWidget());
    require(resolutionGroup && resolutionGroup->title()=="Scan resolution (dpi)", "Unexpected resolution group title");
    auto* resolutionForm=qobject_cast<QFormLayout*>(resolutionGroup->layout());
    require(resolutionForm && resolutionForm->rowCount()==3, "Unexpected resolution form");
    const QStringList modeLabels{"Color", "Grayscale", "Black and white"};
    for (int i=0; i<3; ++i) {
        auto* dpi=window.findChild<QComboBox*>(QString("dpi%1").arg(i));
        auto* label=dpi ? qobject_cast<QLabel*>(resolutionForm->labelForField(dpi)) : nullptr;
        require(label && label->text()==modeLabels.at(i), "Unexpected resolution mode label");
    }
    auto* rotateLeft=toolbarButton(window,"rotate0");
    auto* rotateRight=toolbarButton(window,"rotate1");
    auto* preferences=toolbarButton(window,"preferences");
    auto* about=toolbarButton(window,"about");
    auto checkAbout=[&]{
        require(about->isEnabled(), "About unavailable in Ready");
        const bool online=color->isEnabled();
        if(online) until([&]{return buttonReads>0;},"Online About fixture did not poll buttons");
        const int starts=scanStarts.load();
        about->click();
        auto* dialog=window.findChild<QDialog*>("aboutDialog");
        require(dialog && dialog->isVisible() && QApplication::activeModalWidget()==dialog &&
                !about->isEnabled() && !color->isEnabled() && !preview->isEnabled() && !prefix->isEnabled(),
                "About modal interlock");
        auto* version=dialog->findChild<QLabel*>("aboutVersion");
        auto* icon=dialog->findChild<QLabel*>("aboutIcon");
        require(version && version->text()=="Version 9.8.7" && icon && !icon->pixmap().isNull(),
                "About version or application icon");
        QStringList links;
        bool preciseLicense = false;
        for (auto* label : dialog->findChildren<QLabel*>()) {
            require(!label->text().contains("Designed for the Plustek"), "Redundant About description");
            if (label->text().contains("GNU GPL v3.0 or later") && label->openExternalLinks()) preciseLicense = true;
            if (label->openExternalLinks()) {
                require(label->text().contains(label->toolTip()), "About link target mismatch");
                links << label->toolTip();
            }
        }
        const QStringList expectedLinks{
            "https://github.com/egofree71/opticbook4800-book-scan",
            "https://www.gnu.org/licenses/gpl-3.0.html",
            "https://www.linkedin.com/in/philippe-de-pol/",
            "mailto:opticbook4800.linux@gmail.com",
            "https://www.qt.io/",
            "http://www.sane-project.org/",
            "https://github.com/egofree71/opticbook4800-sane"};
        require(links==expectedLinks && preciseLicense, "Incorrect About links or license");
        const auto groups = dialog->findChildren<QGroupBox*>();
        require(groups.size()==2, "Unexpected About sections");
        auto* projectForm = qobject_cast<QFormLayout*>(groups.at(0)->layout());
        auto* technologyForm = qobject_cast<QFormLayout*>(groups.at(1)->layout());
        require(projectForm && projectForm->rowCount()==5 && technologyForm &&
                technologyForm->rowCount()==3, "Unexpected About rows");
        const auto headings = dialog->findChildren<QLabel*>("aboutSectionTitle");
        auto* disclaimer = dialog->findChild<QLabel*>("aboutDisclaimer");
        require(!dialog->findChild<QLabel*>("aboutCopyright"), "Redundant About copyright notice");
        auto* creator = qobject_cast<QLabel*>(projectForm->itemAt(0, QFormLayout::FieldRole)->widget());
        require(creator && creator->text()==QStringLiteral("Philippe De Pol"), "Missing About creator");
        int creatorMentions = 0;
        for (auto* label : dialog->findChildren<QLabel*>()) {
            if (label->text().contains(QStringLiteral("Philippe De Pol"))) ++creatorMentions;
        }
        require(creatorMentions==1, "Repeated About creator name");
        require(headings.size()==2 && disclaimer && headings.at(0)->text()=="Project" &&
                headings.at(1)->text()=="Technologies and related projects", "Missing About headings");
        const auto left = [dialog](QWidget* widget){
            return widget->mapTo(dialog, widget->contentsRect().topLeft()).x();
        };
        require(left(headings.at(0))==left(disclaimer) && left(headings.at(1))==left(disclaimer),
                "About heading and footer alignment");
        const int labelLeft = left(projectForm->itemAt(0, QFormLayout::LabelRole)->widget());
        const int valueLeft = left(projectForm->itemAt(0, QFormLayout::FieldRole)->widget());
        for (auto* form : {projectForm, technologyForm}) {
            for (int row=0; row<form->rowCount(); ++row) {
                require(left(form->itemAt(row, QFormLayout::LabelRole)->widget())==labelLeft &&
                        left(form->itemAt(row, QFormLayout::FieldRole)->widget())==valueLeft,
                        "About column alignment");
            }
        }
        // Allow the already queued poll to finish, then span several full
        // polling periods. No further sensor read (even a failed one) is allowed.
        QTest::qWait(300);
        const int reads=buttonReads.load();
        // Online, also outlast the post-dialog continuity gap: it must not
        // mask a regression in the modal interlock itself.
        QTest::qWait(online?3500:700);
        require(scanStarts==starts && buttonReads==reads, "About started an acquisition or continued polling");
        auto* buttons=dialog->findChild<QDialogButtonBox*>();
        require(buttons && buttons->button(QDialogButtonBox::Close), "Missing About Close button");
        buttons->button(QDialogButtonBox::Close)->click();
        until([&]{return !window.findChild<QDialog*>("aboutDialog");}, "About dialog not destroyed");
        require(about->isEnabled() && prefix->isEnabled() && scanStarts==starts, "About did not restore controls");
    };
    // Settings may open synchronously from cache or after a worker release.
    auto openPreferences=[&](const std::function<void(QDialog*)>& inspect){
        bool handled=false;
        QTimer inspectTimer;
        inspectTimer.setInterval(10);
        QObject::connect(&inspectTimer,&QTimer::timeout,&window,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog || dialog->windowTitle()!="Settings") return;
            inspectTimer.stop();
            handled=true;
            inspect(dialog);
        });
        inspectTimer.start();
        preferences->click();
        until([&]{return handled && color->isEnabled();},"Settings did not open or release controls");
    };
    auto file=[&](int n){return QDir(output).filePath(QString("scan_%1.png").arg(n,4,10,QChar('0')));};
    auto terminateDialog=[&](const std::function<void()>& open,
                             const std::function<void(QDialog*)>& edit,
                             int signal) {
        bool seen=false, fallback=false;
        QTimer inspect, fallbackTimer;
        fallbackTimer.setSingleShot(true);
        QPointer<QDialog> target;
        QObject::connect(&fallbackTimer,&QTimer::timeout,&window,[&]{
            if(target && target->isVisible()) { fallback=true; target->reject(); }
        });
        inspect.setInterval(10);
        QObject::connect(&inspect,&QTimer::timeout,&window,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog) return;
            inspect.stop();
            seen=true;
            edit(dialog);
            // Bound the synchronous exec() even if signal shutdown regresses.
            target=dialog;
            fallbackTimer.start(2000);
            require(kill(getpid(),signal)==0,"Send dialog termination signal");
        });
        inspect.start();
        open();
        until([&]{return !exit.isEmpty();},"Termination during dialog did not finish");
        require(seen && !fallback && !window.isVisible() && exit.size()==1 &&
                exit.at(0).at(0).toInt()==0,"Dialog termination required manual dismissal");
    };
    if(destroyVisible) {
        until([&]{return saneExits>=1 && prefix->isEnabled();},
              "Missing-backend fixture did not settle");
        // The offscreen platform has no window manager to activate the window.
        // Establish actual focus before editing so destruction exercises focus-out.
        QApplication::setActiveWindow(&window);
        prefix->setFocus(Qt::OtherFocusReason);
        until([&]{return prefix->hasFocus();}, "Visible destruction editor has no focus", 2000);
        prefix->selectAll();
        QTest::keyClicks(prefix, "edited");
        require(window.isVisible() && exit.isEmpty() && scanStarts==0,
                "Visible destruction window/session fixture");
        require(prefix->hasFocus() && prefix->text()=="edited" && prefix->isModified(),
                "Visible destruction editor fixture");
        // No close(): the focused editor's synchronous focus-out during
        // destruction must run while MainWindow's settings still exist.
        return 0;
    }
    if(offlineDialogClose) {
        until([&]{return saneExits>=1;},"Missing-backend fixture did not settle");
        if(args.contains("--close-about")) {
            terminateDialog([&]{about->click();},[&](QDialog* dialog){
                require(dialog->objectName()=="aboutDialog","Expected About");
            },SIGTERM);
        } else if(args.contains("--close-folder")) {
            terminateDialog([&]{widget<QPushButton>(window,"chooseOutputFolder")->click();},[&](QDialog* dialog){
                auto* chooser=qobject_cast<QFileDialog*>(dialog);
                require(chooser && chooser->fileMode()==QFileDialog::Directory,"Expected folder chooser");
                chooser->selectFile(dir.path());
            },SIGHUP);
            require(QSettings().value("folder").toString()==output,"Shutdown committed a folder edit");
        } else {
            const bool jpeg=args.contains("--close-jpeg");
            const int encoder = format->findData(jpeg?"jpg":"tif");
            if (!jpeg && encoder < 0) {
                std::cout << "TIFF encoder unavailable; skipping TIFF dialog test\n";
                return 77;
            }
            require(encoder >= 0, "Expected encoder available");
            format->setCurrentIndex(encoder);
            terminateDialog([&]{widget<QPushButton>(window,"formatSettings")->click();},[&](QDialog* dialog){
                require(dialog->objectName()=="formatSettingsDialog","Expected encoder settings");
                if(jpeg) {
                    auto* quality=dialog->findChild<QSpinBox*>("preferenceQuality");
                    require(quality,"Missing JPEG quality");
                    quality->setValue(73);
                } else {
                    auto* compression=dialog->findChild<QCheckBox*>("tiffCompression");
                    require(compression,"Missing TIFF compression");
                    compression->setChecked(false);
                }
            },SIGINT);
            require(QSettings().value("quality").toInt()==95 &&
                    QSettings().value("tiffCompression").toInt()==1,"Shutdown committed encoder edits");
        }
        require(scanStarts==0 && armAttempts==0 && discoveryCalls==0,"Offline dialog shutdown touched scanner");
        std::cout<<"Offline dialog termination passed\n";
        return 0;
    }
    if(args.contains("--startup-dialog-error")) {
        until([&]{return saneExits>=1;},"Initial powered-off opening did not finish");
        require(!color->isEnabled() && !preferences->isEnabled(),"Offline acquisition enabled");
        QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
        require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("on 1")==4,
                "Deferred opening error power fixture");
        flag.close();
        until([&]{return openingFailureWaiting.load();},"Opening error fixture did not reach gate");
        const int exitsBefore=saneExits.load();
        format->setCurrentIndex(format->findData("jpg"));
        auto* gear=widget<QPushButton>(window,"formatSettings");
        require(gear->isEnabled(),"Offline JPEG settings unavailable");
        bool deferred=false;
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=window.findChild<QDialog*>("formatSettingsDialog");
            if(!dialog) { releaseOpeningFailure=true; return; }
            auto* quality=dialog->findChild<QSpinBox*>("preferenceQuality");
            if(quality) quality->setValue(73);
            releaseOpeningFailure=true;
            QElapsedTimer wait; wait.start();
            while(saneExits<=exitsBefore && wait.elapsed()<3000) QTest::qWait(20);
            // Allow delivery of the queued opening-error signal after cleanup.
            QTest::qWait(200);
            deferred=quality && saneExits>exitsBefore && exit.isEmpty() &&
                QApplication::activeModalWidget()==dialog &&
                !window.findChild<QMessageBox*>("operationError") && !color->isEnabled();
            dialog->accept();
        });
        gear->click();
        require(deferred,"Opening error was not deferred while JPEG dialog was active");
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},
              "Deferred opening error was lost");
        auto* message=window.findChild<QMessageBox*>("operationError");
        require(message->text().contains("Cannot open OpticBook 4800") &&
                QSettings().value("quality").toInt()==73 && !color->isEnabled(),
                "Deferred error diagnostic, settings or interlock");
        message->accept();
        until([&]{return !exit.isEmpty();},"Deferred opening failure did not close");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==1 && scanStarts==0 && armAttempts==0 &&
                discoveryCalls==0 && QSettings().value("quality").toInt()==73 && !window.isVisible(),
                "Deferred opening failure shutdown");
        return 0;
    }
    if(args.contains("--startup-open-error")) {
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},
              "Genuine opening error not reported");
        auto* message=window.findChild<QMessageBox*>("operationError");
        require(window.isVisible() && !color->isEnabled() && !preview->isEnabled() &&
                message->text().contains("Cannot open OpticBook 4800"),"Opening failure interlock or diagnostic");
        message->accept();
        until([&]{return !exit.isEmpty();},"Opening failure did not close");
        require(exit.at(0).at(0).toInt()==1 && scanStarts==0 && armAttempts==0 && !window.isVisible(),
                "Opening failure did not stop cleanly");
        return 0;
    }
    if (args.contains("--startup-offline-close") || args.contains("--startup-wake") || missingBackend) {
        auto* status=widget<QLabel>(window,"scannerStatus");
        auto* fullArea=widget<QAction>(window,"selectEntirePlaten");
        // Require two completed direct opening attempts, not just a delay.
        until([&]{return saneExits>=2;},"Offline retry did not complete");
        require(openAttempts>=2 && discoveryCalls==0,"Offline retries must not enumerate SANE backends");
        require(window.isVisible() && exit.isEmpty() && !QApplication::activeModalWidget() &&
                window.findChildren<QMessageBox*>().isEmpty() && spinnerIdle() &&
                status->isVisible() && status->text().contains("Scanner not detected") &&
                status->text().contains("press a scanner button"), "Offline startup status");
        require(!color->isEnabled() && !gray->isEnabled() && !bw->isEnabled() &&
                !preview->isEnabled() && !preferences->isEnabled() && colorDpi->isEnabled() &&
                prefix->isEnabled() && fullArea->isEnabled() && imageView->hasCachedImage() &&
                isPreview() && selectedCrop()==QRectF(1,2,30,40) &&
                imageView->grab().toImage().pixelColor(imageView->rect().center())==QColor(Qt::black),
                "Offline startup controls or stored crop");
        checkAbout();
        require(!color->isEnabled() && !preferences->isEnabled(), "About enabled offline scan commands");
        fullArea->trigger();
        const auto edited=selectedCrop();
        require(edited.width()>215 && edited.height()>297,"Offline full-platen selection");
        colorDpi->setCurrentIndex(colorDpi->findText("200"));
        const auto gammaBefore=QSettings().value("color/gamma");
        const auto thresholdBefore=QSettings().value("adaptiveThreshold");
        preferences->click();
        QCoreApplication::processEvents();
        require(!QApplication::activeModalWidget() && !preferences->isEnabled() && !color->isEnabled() &&
                QSettings().value("color/gamma")==gammaBefore &&
                QSettings().value("adaptiveThreshold")==thresholdBefore,"Offline Settings must remain disabled");
        require(scanStarts==0 && previewRequests==0 && disarmAttempts==0 && armAttempts==0 &&
                next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Offline startup attempted acquisition or standby");
        if(args.contains("--startup-offline-close") || missingBackend) {
            window.close();
            until([&]{return !exit.isEmpty();},"Offline close did not exit");
            require(exit.size()==1 && exit.at(0).at(0).toInt()==0 && !window.isVisible() &&
                    QSettings().contains("geometry") && selectedCrop()==edited && armAttempts==0 && discoveryCalls==0,
                    "Offline close did not preserve settings or was not clean");
            std::cout<<"Offline startup, editing and clean close passed\n";
            return 0;
        }
        QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
        require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("on 1")==4,
                "Startup wake fixture");
        flag.close();
        until([&]{return color->isEnabled();},"Offline startup did not reconnect");
        require(selectedCrop()==edited && colorDpi->currentText()=="200" &&
                preferences->isEnabled() && preview->isEnabled() &&
                QSettings().value("color/gamma")==gammaBefore &&
                QSettings().value("adaptiveThreshold")==thresholdBefore && !status->isVisible() &&
                disarmAttempts==1 && !QApplication::activeModalWidget(),
                "Initial connection lost offline edits or status");
        QTest::qWait(1000);
        require(scanStarts==0 && previewRequests==0 && next()==1, "Wake button triggered an acquisition");
        window.close();
        until([&]{return !exit.isEmpty();},"Startup wake did not close");
        require(armSuccess==1 && discoveryCalls==0,"Closing cold session did not arm standby or discovery occurred");
        return 0;
    }
    until([&]{return color->isEnabled();},"Scanner did not open without an informational dialog");
    require(!QApplication::activeModalWidget() && window.findChildren<QMessageBox*>().isEmpty(),
            "Unexpected startup dialog");
    require(!QSettings().contains("tone/noticePending") && QSettings().value("tone/version").toInt()==2,
            "Tone version or obsolete notice flag");
    require(window.isVisible() && exit.isEmpty(), "Main window did not open after connection");
    QCoreApplication::processEvents(); // Allow the one-time portrait layout to settle.
    require(previewRequests==0 && scanStarts==0 && imageView->hasCachedImage() && isPreview(),
            "Startup must display the platen without acquisition");
    const auto blankPlaten=imageView->grab().toImage();
    require(blankPlaten.pixelColor(blankPlaten.rect().center())==QColor(Qt::black),
            "Synthetic platen is not black");
    const double platenScale=std::min(double(imageView->width()-8)/850,
                                      double(imageView->height()-8)/1170);
    const QPointF platenOffset((imageView->width()-850*platenScale)/2,
                               (imageView->height()-1170*platenScale)/2);
    require(blankPlaten.pixelColor(qRound(platenOffset.x()+850*platenScale)-5,
                                   imageView->height()/2)==QColor(Qt::black) &&
            blankPlaten.pixelColor(imageView->width()/2,
                                   qRound(platenOffset.y()+1170*platenScale)-5)==QColor(Qt::black) &&
            blankPlaten.pixelColor(0,0)!=QColor(Qt::black),
            "Synthetic platen is not fitted to the physical proportions");
    require(next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Startup consumed a number");
    const auto expectedStandby=qgetenv("OPTICBOOK_TEST_STANDBY");
    if(!expectedStandby.isEmpty())
        require(disarmAttempts==(expectedStandby=="1"?1:0),"Startup standby disarm capability");
    if(args.contains("--manual-preview-fault")) {
        preview->click();
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Manual preview fault not reported");
        auto* message=window.findChild<QMessageBox*>("operationError");
        require(window.isVisible() && !color->isEnabled() && imageView->hasCachedImage() &&
                isPreview() && imageView->grab().toImage()==blankPlaten &&
                selectedCrop()==QRectF(1,2,30,40) && next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),
                "Manual preview fault changed session data");
        message->accept(); until([&]{return color->isEnabled();},"Manual preview fault did not release");
        window.close(); until([&]{return !exit.isEmpty();},"Manual preview fault test did not close");
        require(exit.at(0).at(0).toInt()==0,"Recoverable manual preview fault was terminal");
        std::cout<<"Manual preview fault and clean close passed\n";
        return 0;
    }
    if(args.contains("--manual-preview-cancel") || args.contains("--manual-preview-close")) {
        preview->click();
        until([&]{return cancel->isEnabled();},"Manual preview did not start");
        QTest::qWait(100);
        require(!color->isEnabled() && !preferences->isEnabled() && cancel->isEnabled(),"Manual preview interlock");
        if(args.contains("--manual-preview-close")) {
            window.close(); until([&]{return !exit.isEmpty();},"Close during manual preview failed");
            require(exit.at(0).at(0).toInt()==0 && !window.isVisible() && next()==1 &&
                    selectedCrop()==QRectF(1,2,30,40) && QDir(output).entryList(QDir::Files).isEmpty(),"Manual preview close changed crop or files");
            std::cout<<"Close during manual preview passed\n";
            return 0;
        }
        cancel->click(); until([&]{return color->isEnabled();},"Manual preview cancellation did not release");
        require(imageView->hasCachedImage() && isPreview() && imageView->grab().toImage()==blankPlaten &&
                selectedCrop()==QRectF(1,2,30,40) && next()==1,"Cancelled manual preview changed state");
        preview->click(); until([&]{return color->isEnabled();},"Retry after manual preview cancellation failed");
        require(isPreview() && selectedCrop()==QRectF(1,2,30,40) && next()==1,"Manual preview retry changed crop or number");
        window.close(); until([&]{return !exit.isEmpty();},"Manual preview cancellation test did not close");
        std::cout<<"Manual preview cancellation and retry passed\n";
        return 0;
    }
    if(args.contains("--standby-disarm-fault")) {
        auto* status=widget<QLabel>(window,"scannerStatus");
        until([&]{return status->text().contains("may still be armed");},"Disarm failure not reported");
        require(color->isEnabled() && !QApplication::activeModalWidget(),"Disarm error blocked startup");
        window.close(); until([&]{return !exit.isEmpty();},"Close after disarm failure");
        require(armSuccess==1,"Close after disarm failure did not arm");
        return 0;
    }
    if(args.contains("--cold-direct")) {
        auto* fullArea=widget<QAction>(window,"selectEntirePlaten");
        require(fullArea->isEnabled(),"Cold full-area action unavailable");
        fullArea->trigger();
        const auto full=selectedCrop();
        require(full.width()>215 && full.height()>297 && scanStarts==0,
                "Cold full-area selection acquired or changed bounds");
        const QPoint edge(qRound(platenOffset.x()+850*platenScale),
                          qRound(platenOffset.y()+1170*platenScale));
        const QPoint target(qRound(platenOffset.x()+45*850*platenScale/full.width()),
                            qRound(platenOffset.y()+50*1170*platenScale/full.height()));
        QTest::mousePress(imageView,Qt::LeftButton,Qt::NoModifier,edge);
        QTest::mouseMove(imageView,target);
        QTest::mouseRelease(imageView,Qt::LeftButton,Qt::NoModifier,target);
        const auto edited=selectedCrop();
        require(edited.width()>42 && edited.width()<48 && edited.height()>47 &&
                edited.height()<53 && scanStarts==0, "Cold crop edit was not persisted");
        window.close(); until([&]{return !exit.isEmpty();},"Cold close failed");
        require(armSuccess==1 && scanStarts==0,"Cold close did not arm without acquisition");
        book::MainWindow second;
        QSignalSpy secondExit(&second,&book::MainWindow::exitRequested);
        auto* direct=toolbarButton(second,"scan0");
        until([&]{return direct->isEnabled();},"Cold reopen failed");
        require(disarmAttempts==2 && scanStarts==0 && selectedCrop()==edited &&
                widget<QLabel>(second,"imageInfo")->text()==
                    QString("Scan area: %1 × %2 mm").arg(edited.width(),0,'f',1).arg(edited.height(),0,'f',1),
                "Reopen did not disarm and restore edited selection");
        direct->click(); until([&]{return direct->isEnabled() && QFile::exists(file(1));},"Direct scan failed");
        const QImage page(file(1));
        require(previewRequests==0 && scanStarts==1 && next()==2 &&
                qAbs(page.width()-edited.width()*300/25.4)<2 &&
                qAbs(page.height()-edited.height()*300/25.4)<2,
                "Direct scan did not use the restored crop");
        second.close(); until([&]{return !secondExit.isEmpty();},"Direct scan close failed");
        return 0;
    }
    if(args.contains("--late-cycle-error")) {
        const int arms = armAttempts.load();
        color->click();
        until([&]{return window.findChild<QMessageBox*>("operationError") != nullptr;},
              "Late material error not reported");
        auto* warning = window.findChild<QMessageBox*>("operationError");
        require(warning->text().contains("Scanner cycle ended with an error") &&
                warning->text().contains("scanner.log"), "Missing cycle error guidance");
        require(QFile::exists(file(1)) && !QImage(file(1)).isNull() && next()==2,
                "Late failure invalidated the saved page");
        warning->accept();
        until([&]{return color->isEnabled();}, "Return error did not settle");
        QTest::qWait(3500);
        require(armAttempts.load()==arms, "Standby armed after failed cycle");
        window.close();
        until([&]{return !exit.isEmpty();}, "Late cycle close failed");
        require(armAttempts.load()==arms, "Closing armed after failed cycle");
        return 0;
    }
    if(args.contains("--standby-legacy-cold")) {
        auto* status=widget<QLabel>(window,"scannerStatus");
        until([&]{return coldArmFailures==1 && status->text().contains("after the next scan");},
              "Legacy COLD refusal did not yield its nonmodal notice");
        require(scanStarts==0 && color->isEnabled(),"Legacy refusal acquired or blocked controls");
        window.close(); until([&]{return !exit.isEmpty();},"Legacy close failed");
        require(armAttempts==1,"Legacy refusal was retried on close");
        return 0;
    }
    if(args.contains("--standby-lifecycle")) {
        auto power=[](const QByteArray& state){
            QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write(state)==state.size(),
                    "Standby power fixture");
        };
        until([&]{return armSuccess.load()==1;},"Actual timed arm and busy retry");
        require(armAttempts.load()==2 && standbyGets.load()==0 &&
                !QApplication::activeModalWidget(),"Arm retry or unexpected modal/GET");
        require(!QSettings().contains("automaticStandby"), "Obsolete standby preference retained");
        const int initialPreviews=previewRequests.load();
        openPreferences([&](QDialog* dialog){
            auto* list=dialog->findChild<QListWidget*>("preferenceCategories");
            require(list && list->count()==3 && !dialog->findChild<QCheckBox*>("preferenceAutomaticStandby"),
                    "Unexpected standby setting");
            dialog->accept();
        });
        require(previewRequests==initialPreviews+1 && disarmAttempts.load()==1,
                "Settings did not obtain a real sample from the synthetic platen");
        auto* status=widget<QLabel>(window,"scannerStatus");
        const int beforeScanArm=armSuccess.load();
        color->click();
        until([&]{return next()==2 && color->isEnabled() && armSuccess.load()>beforeScanArm;},"Scan during armed timer");
        const int previews=previewRequests.load();
        auto* footer=widget<QWidget>(window,"sessionFooter");
        const int footerHeight=footer->height();
        const QSize imageSize=imageView->size();
        const QString metadata=info->text();
        power("off");
        until([&]{return !color->isEnabled() && status->text().contains("may be in standby");},
              "Standby presence status not displayed");
        QCoreApplication::processEvents();
        require(info->parentWidget()==footer && status->parentWidget()==footer &&
                !info->wordWrap() && !status->wordWrap() && status->isVisible() &&
                info->geometry().right()<status->geometry().left() &&
                info->geometry().center().y()==status->geometry().center().y() &&
                footer->height()==footerHeight && imageView->size()==imageSize &&
                info->text()==metadata && footer->width()==window.centralWidget()->width(),
                "Standby footer changed image geometry or lost metadata");
        const QSize previousSize=window.size();
        window.resize(window.minimumSizeHint().width(),previousSize.height());
        QCoreApplication::processEvents();
        require(footer->height()==footerHeight && info->text()==metadata &&
                info->geometry().right()<status->geometry().left() &&
                status->geometry().right()<footer->width(),
                "Narrow standby footer overflow or metadata loss");
        window.resize(previousSize);
        QCoreApplication::processEvents();
        require(!preview->isEnabled() && remove->isEnabled() && rotateRight->isEnabled() &&
                !preferences->isEnabled() && imageView->hasCachedImage(),"Offline image controls");
        rotateRight->click();
        until([&]{return rotateRight->isEnabled();},"Offline rotation failed");
        power("on 1");
        until([&]{return color->isEnabled() && !status->isVisible();},"No reactivation on wake");
        require(preferences->isEnabled() && preview->isEnabled() &&
                previewRequests==previews && next()==2,"Wake did not restore controls or initiated an unwanted acquisition");
        const int wakeArms=armSuccess.load();
        until([&]{return armSuccess.load()>wakeArms;}, "COLD timed arm after wake");
        const int coldAttempts=armAttempts.load();
        QTest::qWait(800);
        require(armAttempts.load()==coldAttempts && !QApplication::activeModalWidget() &&
                color->isEnabled() && previewRequests==previews && next()==2 &&
                coldArmFailures==0 && disarmAttempts==2,
                "Cold arm repeated, blocked controls or acquired");
        // A real scan establishes configured rest after a cold wake; closing
        // then arms without waiting for another five-minute idle interval.
        color->click();
        until([&]{return next()==3 && color->isEnabled();},"Post-wake acquisition failed");
        const int beforeClose=armSuccess.load();
        window.close();
        until([&]{return !exit.isEmpty();},"Standby close did not finish");
        require(armSuccess.load()>beforeClose && standbyGets.load()==0,"Close did not arm firmware timer");
        return 0;
    }
    auto* fullArea=widget<QAction>(window,"selectEntirePlaten");
    require(fullArea->isEnabled()==(selectedCrop()==QRectF(1,2,30,40) || args.contains("--minimum-crop")),"Full-area context action eligibility");
    if(args.contains("--close-save"))
        require(selectedCrop().width()>215 && selectedCrop().height()>297,"Missing crop did not default to full platen");
    require(spinnerIdle(),"Incorrect idle progress");
    require(!cancel->isVisible() && !cancel->isEnabled() && cancel->text()=="Cancel scan" &&
            !cancel->icon().pixmap(cancel->iconSize()).isNull(), "Idle cancellation button or missing artwork");
    QTest::keyClick(&window,Qt::Key_Escape);
    require(color->isEnabled() && !cancel->isVisible(), "Escape affected idle state");
    auto* browse=widget<QPushButton>(window,"chooseOutputFolder");
    require(browse->text().isEmpty() && !browse->toolTip().isEmpty() &&
            !browse->accessibleName().isEmpty() && !browse->icon().pixmap(20,20).isNull() &&
            !browse->icon().pixmap(20,20,QIcon::Disabled).isNull(), "Missing folder button artwork or label");
    require(!QImage(":/toolbar/folder-open.png").isNull(), "Missing folder icon fallback");
    require(browse->width()==browse->height() && browse->height()==folder->height() &&
            folder->width()>3*browse->width(), "Folder button is not compact or aligned");
    // Verify actual laid-out field edges, not merely the label minimum sizes.
    const int mainFieldX=colorDpi->mapTo(&window,QPoint(0,0)).x();
    for(auto* field:std::array<QWidget*,7>{widget<QComboBox>(window,"dpi1"),
            widget<QComboBox>(window,"dpi2"),folder,prefix,format,
            widget<QComboBox>(window,"rotation"),widget<QCheckBox>(window,"automaticNumbering")}) {
        require(field->mapTo(&window,QPoint(0,0)).x()==mainFieldX,"Main form field columns not aligned");
    }
    checkFooterAlignment(window,info);
    if (app.arguments().size()==1) {
        // Verify the same directory chooser is reached without changing the output path on cancel.
        bool dialogSeen=false;
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (dialog) {
                dialogSeen=dialog->fileMode()==QFileDialog::Directory;
                dialog->reject();
            } else if (auto* modal=qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                modal->reject();
            }
        });
        QTest::mouseClick(browse,Qt::LeftButton);
        require(dialogSeen && folder->text()==output, "Folder chooser did not open or changed path on cancel");
    }
    // Test the actual action widgets, including icon rendering without an SVG plugin.
    auto* toolbar = widget<QToolBar>(window, "mainToolbar");
    require(toolbar->iconSize()==QSize(40,40) && toolbar->toolButtonStyle()==Qt::ToolButtonIconOnly &&
            window.toolBarArea(toolbar)==Qt::TopToolBarArea && !toolbar->isMovable() && !toolbar->isFloatable() && !toolbar->toggleViewAction()->isVisible(),
            "Incorrect toolbar placement or style");
    const QStringList expectedToolbarActions{"zoomIn", "zoomOut", "zoomFit", "zoomActual", "|",
                               "rotate0", "rotate1", "|", "acquirePreview", "scan0", "scan1", "scan2",
                               "|", "deleteLast", "|", "preferences", "aboutSpacer", "about"};
    QStringList names;
    for (auto* action : toolbar->actions()) {
        if (action->isSeparator()) {
            names << "|";
            continue;
        }
        names << action->objectName();
        if (action->objectName()=="aboutSpacer") {
            require(toolbar->widgetForAction(action)->sizePolicy().horizontalPolicy()==QSizePolicy::Expanding,
                    "About spacer does not expand");
            continue;
        }
        require(!action->toolTip().isEmpty() && !action->icon().pixmap(40,40).isNull() &&
                !action->icon().pixmap(40,40,QIcon::Disabled).isNull(), "Missing toolbar artwork or tooltip");
        if (action->objectName()=="acquirePreview")
            require(action->toolTip()=="Preview", "Incorrect preview tooltip");
        if (action->objectName()=="preferences")
            require(action->toolTip()=="Image settings", "Incorrect image settings tooltip");
        require(!window.findChild<QPushButton*>(action->objectName()), "Duplicate legacy action button");
    }
    require(names==expectedToolbarActions, "Incorrect toolbar order or grouping");
    if (args.size()==1) {
        checkAbout();
        require(color->isEnabled(), "About did not restore online scanning");
    }
    require(!window.findChild<QPushButton*>("previewButton") &&
            !window.findChild<QAction*>("rotate2") &&
            !window.findChild<QPushButton*>("cropView") && !window.findChild<QPushButton*>("pageView") &&
            !window.findChild<QPushButton*>("fullArea"), "Obsolete view, reset or toolbar action");
    require(preview->isEnabled(), "Preview unavailable on empty startup view");
    auto requireZoomEnabled = [&](bool enabled) {
        for (const char* name : {"zoomIn", "zoomOut", "zoomFit", "zoomActual"}) {
            auto* button = toolbarButton(window, name);
            require(button->isEnabled() == enabled && button->defaultAction()->isEnabled() == enabled,
                    "Incorrect zoom action eligibility");
        }
    };
    requireZoomEnabled(false);

    if(args.contains("--close-settings")) {
        preview->click();
        until([&]{return color->isEnabled();},"Settings preview failed");
        const int gamma=QSettings().value("color/gamma",100).toInt();
        terminateDialog([&]{preferences->click();},[&](QDialog* dialog){
            require(dialog->windowTitle()=="Settings","Expected image settings");
            auto* field=dialog->findChild<QDoubleSpinBox*>("colorGamma");
            require(field,"Missing gamma field");
            field->setValue(1.75);
        },SIGTERM);
        require(scanStarts==1 && QSettings().value("color/gamma").toInt()==gamma &&
                QDir(output).entryList(QDir::Files).isEmpty(),"Shutdown committed image settings or started a scan");
        return 0;
    } else if(args.contains("--destination-check")) {
        const auto restricted=dir.filePath("restricted");
        require(QDir().mkpath(restricted),"Destination access fixture");
        if(::geteuid()!=0) {
            require(::chmod(QFile::encodeName(restricted).constData(),0555)==0,"Read-only destination fixture");
            folder->setText(restricted);
        } else {
            folder->setText(dir.filePath("absent"));
        }
        color->click();
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Destination failure not reported");
        require(scanStarts==0 && !retry->isVisible() && spinnerIdle(),
                "Unusable destination started an acquisition or entered save recovery");
        if(::geteuid()!=0)
            require(::chmod(QFile::encodeName(restricted).constData(),0700)==0,"Restore destination access");
        window.findChild<QMessageBox*>("operationError")->accept();
        until([&]{return color->isEnabled();},"Destination failure did not restore Ready");
        folder->setText(output);
        color->click();
        until([&]{return next()==2 && color->isEnabled();},"Valid destination did not recover");
        require(scanStarts==1,"Unexpected acquisition count");
        window.close(); until([&]{return !exit.isEmpty() && !window.isVisible();},"Destination check shutdown failed");
        require(exit.at(0).at(0).toInt()==0,"Destination check shutdown error");
        std::cout<<"Destination checked before SANE start; valid destination recovered\n";
        return 0;
    } else if(args.contains("--frame-parameters")) {
        color->click();
        until([&]{return next()==2 && color->isEnabled();},"Initial valid page not saved");
        const QImage first(file(1));
        const QString firstInfo=info->text();
        const auto cropBefore=selectedCrop();
        mismatchOnNextStart=true;
        color->click();
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},
              "Inconsistent frame parameters not reported");
        auto* error=window.findChild<QMessageBox*>("operationError");
        require(error->text().contains("Backend frame dimensions differ") &&
                !retry->isVisible() && next()==2 && !QFileInfo::exists(file(2)),
                "Invalid frame published or entered save recovery");
        error->accept();
        until([&]{return color->isEnabled();},"Frame rejection did not restore Ready");
        require(!first.isNull() && QImage(file(1))==first && info->text()==firstInfo &&
                selectedCrop()==cropBefore && remove->isEnabled() && imageView->hasCachedImage(),
                "Frame rejection discarded the previous eligible page");
        color->click();
        until([&]{return next()==3 && color->isEnabled();},"Acquisition after invalid frame failed");
        require(scanStarts==3 && openAttempts==1 && !QImage(file(2)).isNull(),
                "Recovery reopened the session or did not publish the next page");
        std::cout<<"Invalid frame rejected without publication; same session recovered\n";
        window.close(); until([&]{return !exit.isEmpty() && !window.isVisible();},"Frame validation shutdown failed");
        require(exit.at(0).at(0).toInt()==0,"Frame validation shutdown error");
        return 0;
    } else if(args.contains("--literal-retry")) {
        widget<QCheckBox>(window,"automaticNumbering")->setChecked(false);
        prefix->setText("literal");
        const auto path=QDir(output).filePath("literal.png");
        QImage original(20,20,QImage::Format_RGB888);
        original.fill(Qt::red);
        require(original.save(path),"Literal target fixture");
        bool confirmed=false;
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=window.findChild<QMessageBox*>("confirmOverwrite");
            if(dialog) { confirmed=true; dialog->button(QMessageBox::Yes)->click(); }
        });
        {
            StartReturnGate gate;
            gray->click();
            until([&]{return startReturnWaiting && info->text().startsWith("Scanning literal.png");},
                  "Literal path not prepared at scan gate", 10000);
            require(confirmed && QFile::remove(path),"Remove approved target during acquisition");
        }
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Missing approved target not reported");
        require(!startGateTimedOut,"Scan gate timed out before literal target removal");
        auto* warning=window.findChild<QMessageBox*>("operationError");
        require(warning->text().contains("Approved destination no longer exists") && retry->isVisible(),
                "Missing approved target did not enter safe retry state");
        require(original.save(path),"Recreated literal target fixture");
        warning->accept();
        until([&]{return !window.findChild<QMessageBox*>("operationError");},"Dismiss missing-target error");
        retry->click();
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Retry overwrote a recreated target");
        require(QImage(path).convertToFormat(original.format())==original && retry->isVisible(),
                "Replacement approval was not revoked");
        require(QFile::remove(path),"Clear recreated target");
        window.findChild<QMessageBox*>("operationError")->accept();
        until([&]{return !window.findChild<QMessageBox*>("operationError");},"Dismiss collision error");
        retry->click();
        until([&]{return color->isEnabled() && QFile::exists(path);},"No-replace retry failed");
        require(scanStarts==1 && QImage(path).size()==QSize(354,472) && remove->isEnabled(),
                "Retry reacquired or lost the pending page");
        window.close(); until([&]{return !exit.isEmpty() && !window.isVisible();},"Literal retry shutdown failed");
        require(exit.at(0).at(0).toInt()==0,"Literal retry shutdown error");
        std::cout<<"Missing literal target revoked overwrite and retried safely\n";
        return 0;
    } else if(args.contains("--close-overwrite")) {
        widget<QCheckBox>(window,"automaticNumbering")->setChecked(false);
        prefix->setText("existing");
        const auto path=QDir(output).filePath("existing.png");
        QImage original(10,10,QImage::Format_RGB32);
        original.fill(Qt::red);
        require(original.save(path),"Existing file fixture");
        terminateDialog([&]{color->click();},[&](QDialog* dialog){
            require(dialog->objectName()=="confirmOverwrite","Expected overwrite confirmation");
        },SIGTERM);
        require(scanStarts==0 && QImage(path)==original,"Shutdown approved an overwrite");
        return 0;
    } else if(args.contains("--dialog-buttons")) {
        // The real simulation endpoint returns the scripted presses on its
        // next reads, modelling reports retained while no client listens.
        until([&]{return buttonReads>=4;},"Initial button poll missing");
        about->click();
        auto* dialog=window.findChild<QDialog*>("aboutDialog");
        require(dialog && dialog->isVisible(),"About not visible");
        QTest::qWait(50);
        dialog->reject();
        until([&]{return buttonReads>=8;},"Button polling did not resume");
        require(scanStarts==0 && next()==1,"A retained press started a scan after a short dialog");
        QFile log(qEnvironmentVariable("OPTICBOOK4800_SIM_BUTTON_LOG"));
        require(log.open(QIODevice::ReadOnly),"Button endpoint log missing");
        const auto reads=log.readAll();
        require(reads.contains("2 color\n") && reads.contains("3 delete\n") && reads.contains("4 none\n"),
                "The driver did not drain both retained events");
        until([&]{return next()==2 && color->isEnabled();},"New physical press after drain was not handled");
        require(scanStarts==1 && QFile::exists(file(1)),"Unexpected acquisition after resuming buttons");
        window.close();
        until([&]{return !exit.isEmpty();},"Dialog button test did not shut down");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0 && !window.isVisible(),"Dialog button shutdown failed");
        std::cout<<"Short dialog retained button drain and new press passed\n";
        return 0;
    } else if(args.contains("--dialog-poll-error")) {
        holdPanelFault=true;
        panelFault=true;
        until([&]{return panelFaultWaiting.load();},"Panel error fixture did not reach gate");
        about->click();
        auto* dialog=window.findChild<QDialog*>("aboutDialog");
        require(dialog && dialog->isVisible(),"About not visible");
        holdPanelFault=false;
        until([&]{return panelFailures>=1;},"Panel fault not delivered");
        QTest::qWait(100);
        require(!window.findChild<QMessageBox*>("operationError"),"Panel error interrupted About");
        dialog->reject();
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},
              "Persistent polling error lost after About");
        window.findChild<QMessageBox*>("operationError")->accept();
        const int faults=panelFailures.load();
        until([&]{return panelFailures>faults;},"Panel polling did not resume after error");
        QTest::qWait(300);
        require(!window.findChild<QMessageBox*>("operationError"),"Persistent panel error opened duplicate dialog");
        panelFault=false;
        const int reads=buttonReads.load();
        until([&]{return buttonReads>=reads+8;},"Successful panel polling did not resume");
        panelFault=true;
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},
              "New polling error after recovery was suppressed");
        panelFault=false;
        window.findChild<QMessageBox*>("operationError")->accept();
        require(scanStarts==0 && next()==1,"Polling error started a scan");
        window.close();
        until([&]{return !exit.isEmpty();},"Dialog error test did not shut down");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0 && !window.isVisible(),"Dialog error shutdown failed");
        std::cout<<"Deferred polling error, deduplication and recovery passed\n";
        return 0;
    } else if (app.arguments().contains("--minimum-crop")) {
        const auto restored=selectedCrop();
        require(qAbs(restored.width()-12.7)<1e-8 && qAbs(restored.height()-12.7)<1e-8,
                "Legacy small crop did not grow to the minimum");
        require(restored.left()<210 && restored.top()<290,"Small crop did not shift inward at platen edge");
        gray->click();
        until([&]{return next()==2 && color->isEnabled();},"Minimum crop scan failed");
        const QImage saved(file(1));
        require(saved.width()>=149 && saved.width()<=150 && saved.height()>=149 && saved.height()<=150,
                "Incorrect minimum crop image dimensions");
        require(selectedCrop()==restored,"Minimum crop changed after scan");
        preview->click();
        until([&]{return isPreview() && color->isEnabled();},"Minimum crop preview failed");
        require(selectedCrop()==restored,"Explicit preview changed restored minimum crop");
        require(fullArea->isEnabled(),"Full-area action unavailable");
        fullArea->trigger();
        const auto full=selectedCrop();
        require(qAbs(restored.right()-full.right())<1e-8 && qAbs(restored.bottom()-full.bottom())<1e-8,
                "Restored crop not aligned to far platen edge");
        window.close(); until([&]{return !window.isVisible() && !exit.isEmpty();},"Minimum crop test did not close");
        std::cout<<"Minimum crop restoration, scan and explicit full-area selection passed\n";
        return 0;
    }

    if (app.arguments().contains("--return-success")) {
        // Hold only the reported software status; the underlying simulation
        // still runs its normal acquisition, EOF, save and HOME sequence.
        holdBusy.store(true);
        const int initialBusyReads = busyReads.load();
        color->click();
        until([&]{return QFile::exists(file(1)) && !isPreview() &&
                        busyReads.load() > initialBusyReads;}, "Saved page did not enter busy interlock");
        const int initialButtonReads = buttonReads.load();
        const int returningReads = busyReads.load();
        until([&]{return busyReads.load() > returningReads;}, "Busy status not polled again");
        require(!color->isEnabled() && !gray->isEnabled() && !bw->isEnabled() &&
                !preview->isEnabled() && !remove->isEnabled() && !preferences->isEnabled() &&
                !rotateLeft->isEnabled() && toolbarButton(window,"zoomIn")->isEnabled(), "Incorrect commands during successful return");
        require(!cancel->isVisible() && !cancel->isEnabled() && spinnerActive() && imageView->hasCachedImage() && info->text().contains("scan_0001.png"),
                "Successful return lost spinner or committed page");
        const auto returnFrame=activity->grab().toImage();
        until([&]{return activity->grab().toImage()!=returnFrame;}, "Spinner did not animate during return", 2000);
        require(buttonReads.load() == initialButtonReads, "Physical buttons polled during return");
        holdBusy.store(false);
        until([&]{return color->isEnabled();}, "Success interlock did not clear");
        require(spinnerIdle() && remove->isEnabled() && next()==2, "Committed page eligibility lost");
        requireZoomEnabled(true);
        holdBusy.store(true);
        const int beforePreview = busyReads.load();
        preview->click();
        until([&]{return isPreview() && busyReads.load() > beforePreview;}, "Preview did not enter busy interlock");
        require(!cancel->isVisible() && !cancel->isEnabled() && !color->isEnabled() && !preview->isEnabled() && spinnerActive() && next()==2, "Preview return interlock or numbering");
        requireZoomEnabled(false);
        holdBusy.store(false);
        until([&]{return color->isEnabled();}, "Preview interlock did not clear");
        require(spinnerIdle(), "Spinner continued after preview release");
        requireZoomEnabled(false);
        std::cout << "Animated success and preview return interlocks passed\n";
    } else if (app.arguments().contains("--settings-preview-cancel") ||
               app.arguments().contains("--settings-preview-fault")) {
        const bool fault=app.arguments().contains("--settings-preview-fault");
        const auto cropBefore=selectedCrop();
        auto setPower=[](const QByteArray& state){
            QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write(state)==state.size(),
                    "Settings preview power fixture");
        };
        for(bool afterScan:{false,true}) {
            if(afterScan) {
                color->click();
                until([&]{return next()==2 && color->isEnabled();},"Scan before interrupted Settings preview failed");
                require(!isPreview(),"Saved page not displayed before Settings request");
            }
            const auto savedView=imageView->grab().toImage();
            const QImage savedImage(afterScan?file(1):QString());
            if(fault) setPower("off");
            holdBusy.store(true);
            const int before=busyReads.load();
            preferences->click();
            if(!fault) {
                QTest::qWait(150);
                require(cancel->isEnabled(),"Settings preview finished before cancellation");
                cancel->click();
            }
            until([&]{return busyReads.load()>before;},"Interrupted Settings preview did not reach interlock");
            require(!QApplication::activeModalWidget() && !preferences->isEnabled() && !color->isEnabled(),
                    "Settings opened before scanner release");
            bool dialogSeen=false, errorSeen=false, hintSeen=false;
            QTimer inspectTimer;
            inspectTimer.setInterval(10);
            QObject::connect(&inspectTimer,&QTimer::timeout,&window,[&]{
                if(auto* error=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                    errorSeen=true;
                    QTimer::singleShot(0,error,&QDialog::accept);
                    return;
                }
                auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if(!dialog || dialog->windowTitle()!="Settings") return;
                dialogSeen=true;
                for(auto* label:dialog->findChildren<QLabel*>())
                    hintSeen=hintSeen || label->text()=="Acquire a platen preview to see the effect of these adjustments.";
                dialog->reject();
            });
            inspectTimer.start();
            holdBusy.store(false);
            until([&]{return dialogSeen && (fault || color->isEnabled());},"Interrupted Settings preview did not settle");
            inspectTimer.stop();
            if(fault) {
                setPower("on");
                until([&]{return color->isEnabled();},"Settings preview power recovery");
            }
            require(errorSeen==fault && hintSeen && imageView->hasCachedImage() && selectedCrop()==cropBefore &&
                    next()==(afterScan?2:1) && QDir(output).entryList(QDir::Files).size()==(afterScan?1:0) &&
                    imageView->grab().toImage()==savedView &&
                    (afterScan ? (!isPreview() && QImage(file(1))==savedImage) : isPreview()),
                    "Interrupted Settings preview committed data or lost configuration access");
            const int attempts=previewRequests.load();
            openPreferences([&](QDialog* dialog){dialog->reject();});
            require(isPreview() && selectedCrop()==cropBefore && next()==(afterScan?2:1) && previewRequests==attempts+1,
                    "Settings preview retry did not succeed");
        }
        std::cout << "Interrupted Settings preview, release and retry passed\n";
    } else if (app.arguments().contains("--signal-scan")) {
        const auto gate = qEnvironmentVariable("OPTICBOOK4800_SIM_PREFIX_GATE");
        require(!gate.isEmpty(), "Missing signal prefix gate");
        color->click();
        until([&]{return info->text().endsWith('%');}, "No partial image before signal");
        const int signum = qEnvironmentVariableIntValue("OPTICBOOK_TEST_SIGNAL");
        require(signum == SIGINT || signum == SIGTERM || signum == SIGHUP, "Invalid test signal");
        require(kill(getpid(), signum) == 0, "Send termination signal");
        until([&]{return !cancel->isEnabled();}, "Signal did not request cancellation");
        // Repeat while the worker is still blocked: must not bypass cleanup.
        require(kill(getpid(), signum) == 0, "Repeat termination signal");
        { QFile f(gate); require(f.open(QIODevice::WriteOnly) && f.write("release")==7,"Release gate"); }
        until([&]{return !window.isVisible() && !exit.isEmpty();}, "Signal did not shut down cleanly");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Signal exit code");
        require(QDir(output).entryList(QDir::Files).isEmpty(), "Signal published an incomplete page");
        std::cout << "Termination signal " << signum << " and repeated signal passed\n";
        return 0;
    } else if (app.arguments().contains("--progressive") || app.arguments().contains("--progressive-fault") ||
               app.arguments().contains("--progressive-quarter")) {
        // The simulation blocks after a raw prefix, so a complete image/EOF
        // cannot arrive before we release the gate. No timing guess is needed.
        const auto gate=qEnvironmentVariable("OPTICBOOK4800_SIM_PREFIX_GATE");
        require(!gate.isEmpty(),"Missing progressive gate");
        auto release=[&]{ QFile f(gate); require(f.open(QIODevice::WriteOnly) && f.write("release")==7,"Release gate"); };
        auto* view=widget<book::ImageView>(window,"imageView");
        const bool quarter = app.arguments().contains("--progressive-quarter");
        if (quarter) {
            widget<QComboBox>(window,"rotation")->setCurrentIndex(1);
            prefix->setText("p%1_%3_");
        }
        color->click();
        require(spinnerActive() && info->text().startsWith("Scanning"), "No preparation activity");
        until([&]{return info->text().endsWith('%');},"No display before EOF");
        require(cancel->isVisible() && cancel->isEnabled() && cancel->text()=="Cancel scan" && spinnerActive() && next()==1,"Progress committed a page or hid cancellation");
        if (quarter) require(info->text().contains("p%1_%3_0001.png") &&
                             info->text().endsWith('%') && !info->text().endsWith("%2%"),
                             "Progress replaced a literal filename placeholder");
        require(imageView->hasCachedImage(),"Partial scan discarded the committed platen");
        require(activity->parentWidget()==view &&
                (activity->geometry().center()-view->rect().center()).manhattanLength()<=2,
                "Spinner not centered over image");
        const auto firstFrame=activity->grab().toImage();
        until([&]{return activity->grab().toImage()!=firstFrame;}, "Spinner did not animate during partial delivery", 2000);
        require(spinnerActive(), "Spinner disappeared during partial delivery");
        release();
        if (app.arguments().contains("--progressive-fault")) {
            until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Partial failure not reported");
            require(spinnerIdle() && next()==1 && QDir(output).entryList(QDir::Files).isEmpty() &&
                    isPreview() && imageView->grab().toImage()==blankPlaten,
                    "Partial failure did not restore the synthetic platen");
            window.findChild<QMessageBox*>("operationError")->accept();
            until([&]{return color->isEnabled();},"Partial failure did not restore ready state");
            window.close();
            until([&]{return !window.isVisible() && !exit.isEmpty();},"Partial failure shutdown");
            require(exit.size()==1 && exit.at(0).at(0).toInt()==0,"Partial failure exit code");
            std::cout<<"Partial delivery followed by I/O failure passed\n";
            return 0;
        }
        until([&]{return color->isEnabled() && next()==2;},"Progressive scan did not save");
        require(spinnerIdle(), "Spinner remained after page release");
        const auto metadata=info->text();
        const QString savedName=quarter ? QStringLiteral("p%1_%3_0001.png") : QStringLiteral("scan_0001.png");
        const auto bytes=QFileInfo(QDir(output).filePath(savedName)).size();
        const auto expectedSize=bytes<1000000 ? QString::number(bytes/1000)+" KB" :
            QString::number(bytes/1000000.0,'f',1)+" MB";
        require(bytes>0 && metadata.endsWith(expectedSize), "Incorrect decimal file size in footer");
        if (quarter) require(metadata.startsWith("p%1_%3_0001.png") &&
                             metadata.contains("3510 × 2550 px") &&
                             QImageReader(QDir(output).filePath("p%1_%3_0001.png")).size()==QSize(3510,2550),
                             "Quarter rotation or literal filename metadata incorrect");
        const auto previous=view->grab().toImage();
        require(QFile::remove(gate),"Reset gate");
        color->click();
        until([&]{return info->text().endsWith('%');},"Second progressive scan not visible");
        // Exclude the spinner itself: changing animation pixels cannot prove
        // that the live acquisition is actually visible.
        auto withoutSpinner=[&](QImage image) {
            QPainter painter(&image);
            painter.fillRect(activity->geometry(), Qt::black);
            painter.end();
            return image;
        };
        require(withoutSpinner(view->grab().toImage())!=withoutSpinner(previous) && next()==2,
                "Partial image not displayed or file published");
        holdBusy.store(true);
        const int beforeCancel = busyReads.load();
        cancel->click();
        require(cancel->isVisible() && !cancel->isEnabled() && cancel->text()=="Cancelling…" && spinnerActive(), "Incorrect cancellation request UI");
        release();
        until([&]{return busyReads.load()>beforeCancel;}, "Cancelled scan did not enter return interlock");
        require(!cancel->isVisible() && !cancel->isEnabled() && spinnerActive() && !color->isEnabled() && info->text()==metadata,
                "Cancellation return lost spinner, interlock or restored metadata");
        holdBusy.store(false);
        until([&]{return color->isEnabled();},"Progressive cancellation did not finish");
        require(!cancel->isVisible() && !cancel->isEnabled() && cancel->text()=="Cancel scan" && spinnerIdle(), "Cancellation UI not reset after release");
        require(next()==2 && info->text()==metadata && !isPreview() &&
                view->grab().toImage()==previous,"Cancellation did not restore cached view");
        require(!window.findChild<QMessageBox*>("operationError"),"Unexpected cancellation error");
        // A fresh preview is also progressive, unrotated and unnumbered.
        require(QFile::remove(gate),"Reset preview gate");
        preview->click();
        until([&]{return info->text().endsWith('%');},"Preview not progressive");
        if (!quarter) {
            const auto live=view->grab().toImage();
            const double scale=std::min(double(view->width()-8)/850,(view->height()-8)/1170.0);
            const int y=qRound((view->height()-1170*scale)/2)+2;
            const int center=view->width()/2;
            for(int x=center-20;x<=center+20;++x)
                require(live.pixelColor(x,y)==QColor(Qt::white),"Preview pixels not corrected before EOF");
        }
        release();
        until([&]{return color->isEnabled();},"Preview did not finish");
        require(spinnerIdle() && isPreview() && next()==2,"Preview consumed a number or lost crop view");
        const auto previewImage=view->grab().toImage();
        const auto previewInfo=info->text();
        const auto cropBefore=selectedCrop();
        require(QFile::remove(gate),"Reset cancelled preview gate");
        preview->click();
        until([&]{return info->text().endsWith('%');},"No partial preview before cancel");
        require(cancel->isVisible() && cancel->isEnabled(),"Preview cancellation not visible");
        QTest::keyClick(&window,Qt::Key_Escape);
        until([&]{return !cancel->isEnabled();},"Escape did not request cancellation");
        require(cancel->isVisible() && cancel->text()=="Cancelling…", "Preview cancellation state");
        release();
        until([&]{return color->isEnabled();},"Partial preview cancellation failed");
        require(!cancel->isVisible() && !cancel->isEnabled(), "Cancel remained after preview cancellation");
        require(selectedCrop()==cropBefore && info->text()==previewInfo && view->grab().toImage()==previewImage && next()==2,
                "Partial preview cancellation lost previous selection or view");
        std::cout<<"Progressive page and preview before EOF, cancellation and cache restoration passed\n";
    } else if (app.arguments().contains("--close-scan")) {
        color->click();
        QTest::qWait(150);
        require(cancel->isEnabled(), "Acquisition finished before close test");
        window.close();
        until([&]{return !window.isVisible() && !exit.isEmpty();}, "Close during acquisition failed");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
        require(QDir(output).entryList(QDir::Files).isEmpty(), "Close during scan published an image");
        std::cout << "Close during acquisition passed\n";
        return 0;
    } else if (app.arguments().contains("--close-save")) {
        // A larger full-platen frame makes the save interval observable.
        widget<QComboBox>(window,"dpi1")->setEditText("600");
        gray->click();
        until([&]{return info->text().startsWith("Saving");}, "Did not observe save in progress");
        require(!cancel->isVisible() && !cancel->isEnabled() && spinnerActive(), "Incorrect saving controls");
        QTest::keyClick(&window,Qt::Key_Escape);
        require(!cancel->isVisible(), "Escape exposed cancellation during saving");
        holdBusy.store(true);
        window.close();
        require(info->text().startsWith("Closing after the current operation"),"Deferred save closure not shown");
        const int reads=busyReads.load();
        until([&]{return busyReads.load()>reads && QFile::exists(file(1));},"Save did not enter held return");
        require(window.isVisible() && exit.isEmpty() && info->text().startsWith("Closing after the current operation"),
                "Deferred closure indication was lost during return");
        holdBusy.store(false);
        until([&]{return !window.isVisible() && !exit.isEmpty();}, "Close during save failed");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
        // Simulation full-platen dimensions at 600 dpi, not a physical measurement.
        require(QImageReader(file(1)).size() == QSize(5100, 7020), "Close during save lost or truncated page");
        require(QDir(output).entryList(QDir::Files|QDir::Hidden).size()==1, "Temporary file left after close");
        std::cout << "Close during save passed\n";
        return 0;
    } else if (app.arguments().contains("--fault") || app.arguments().contains("--power")) {
        const bool power = app.arguments().contains("--power");
        // The harness supplies either a synthetic power switch or an injected
        // disconnect; neither path touches real USB hardware.
        if (power) {
            QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("off") == 3, "Power fixture");
        }
        color->click();
        until([&]{return window.findChild<QMessageBox*>("operationError") != nullptr;}, "Expected I/O error not shown");
        auto* message = window.findChild<QMessageBox*>("operationError");
        require(message->text().contains("powered on") && message->text().contains("scanner.log"), "Missing I/O recovery guidance");
        require(next()==1, "Failed acquisition consumed a number");
        if (power) {
            QFile flag(qEnvironmentVariable("OPTICBOOK4800_SIM_POWER_FILE"));
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("on") == 2, "Power restore");
            flag.close();
            message->accept();
            until([&]{return color->isEnabled();},"Scanner unavailable after reconnect");
            require(window.isVisible() && exit.isEmpty(), "Temporary power loss closed the session");
            color->click();
            until([&]{return next()==2 && color->isEnabled();}, "Power-on recovery failed");
            // A rejected preview must not reset the selection or replace
            // the committed page, even after a recoverable device error.
            const auto cropBefore=selectedCrop();
            const auto pageBefore=imageView->grab().toImage();
            const auto infoBefore=info->text();
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("off")==3,"Preview power fixture");
            flag.close();
            preview->click();
            until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Preview failure not reported");
            window.findChild<QMessageBox*>("operationError")->accept();
            require(flag.open(QIODevice::WriteOnly | QIODevice::Truncate) && flag.write("on")==2,"Preview power restore");
            flag.close();
            until([&]{return color->isEnabled();},"Preview failure did not restore ready state");
            require(selectedCrop()==cropBefore && info->text()==infoBefore &&
                    imageView->grab().toImage()==pageBefore && next()==2 && rotateRight->isEnabled(),
                    "Failed preview reset crop or lost previous page");
        } else {
            window.close();
            until([&]{return !window.isVisible() && !exit.isEmpty();}, "Close request lost while dialog open");
            require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
            std::cout << "Fault guidance and close during modal passed\n";
            return 0;
        }
        std::cout << "Power-cycle recovery and error guidance passed\n";
    } else if(app.arguments().contains("--cancel-inflight")) {
        // The harness delays the simulated main bulk transfer so cancellation
        // happens during acquisition rather than before sane_start.
        color->click();
        QTest::qWait(150);
        require(cancel->isEnabled(), "Acquisition finished before cancellation test");
        cancel->click();
        QTest::qWait(100);
        require(!color->isEnabled() && !gray->isEnabled() && !bw->isEnabled() && !preview->isEnabled(),
                "Commands enabled before release of cancelled scan");
        until([&]{return color->isEnabled();}, "Cancelled scanner did not become ready");
        require(!window.findChild<QMessageBox*>("operationError") && next()==1, "Cancellation reported error or saved page");
        requireZoomEnabled(false);
        color->click();
        until([&]{return next()==2 && color->isEnabled();}, "Immediate restart after cancellation failed");
        std::cout << "In-flight cancellation, interlock and restart passed\n";
    } else if(app.arguments().contains("--settings-preview-close")) {
        // Closing during a Settings-triggered preview cancels it, waits for
        // backend release and shuts down without opening the deferred dialog.
        const auto cropBefore=selectedCrop();
        bool dialogSeen=false;
        QTimer watch;
        watch.setInterval(5);
        QObject::connect(&watch,&QTimer::timeout,&window,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(dialog && dialog->windowTitle()=="Settings") { dialogSeen=true; dialog->reject(); }
        });
        watch.start();
        preferences->click();
        QTest::qWait(150);
        require(cancel->isEnabled(),"Settings preview finished before close");
        window.close();
        until([&]{return !window.isVisible() && !exit.isEmpty();},"Close during Settings preview failed");
        watch.stop();
        require(!dialogSeen && exit.size()==1 && exit.at(0).at(0).toInt()==0 && next()==1 &&
                QSettings().value("crop").toRectF()==cropBefore,
                "Close during Settings preview opened Settings, failed or changed the crop");
        std::cout<<"Close during Settings preview passed\n";
        return 0;
    } else if(app.arguments().contains("--buttons")) {
        until([&]{return QFile::exists(file(1)) && QFile::exists(file(2)) && next()==4;},"Scripted scans not completed");
        // File removal can become visible before the queued GUI completion
        // signal is handled. Wait for both the filesystem and the ready UI.
        until([&]{return next()==3 && !QFile::exists(file(3)) && color->isEnabled();},
              "Scripted Delete did not complete or restore scan controls");
        require(!remove->isEnabled(),"Unexpected controls after deletion");
        if(!expectedAdaptive.isEmpty()) {
            const bool supported=expectedAdaptive=="1";
            require(adaptiveSets==(supported?1:0) && (!supported || lastAdaptive==1),"Physical B&W button did not apply adaptive preference");
            require(thresholdSets==(supported?0:1) && (supported || lastThreshold==129),"Physical B&W button did not apply manual fallback");
        }
        std::cout<<"GUI physical-button workflow passed\n";
    } else if(app.arguments().contains("--output-settings")) {
        auto* numbering=widget<QCheckBox>(window,"automaticNumbering");
        auto* gear=widget<QPushButton>(window,"formatSettings");
        auto* rotation=widget<QComboBox>(window,"rotation");
        require(numbering->isChecked() && !gear->isEnabled(),"Default output controls");
        numbering->setChecked(false);
        require(!QSettings().value("automaticNumbering").toBool() && rotation->currentIndex()==0 &&
                !qobject_cast<QStandardItemModel*>(rotation->model())->item(4)->isEnabled(),"Literal rotation or persistence");
        prefix->setText("W1a");
        const auto path=QDir(output).filePath("W1a.png");
        color->click(); until([&]{return QFileInfo::exists(path) && color->isEnabled();},"Literal scan failed");
        require(QDir(output).entryList(QDir::Files)==QStringList{"W1a.png"} && !isPreview(),"Unexpected literal suffix");
        const auto original=QImage(path);
        bool confirmed=false;
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=window.findChild<QMessageBox*>("confirmOverwrite");
            if(dialog) { confirmed=true; dialog->button(QMessageBox::Cancel)->click(); }
        });
        color->click();
        require(confirmed && color->isEnabled() && QImage(path)==original,"Overwrite cancellation");
        const int before=previewRequests;
        format->setCurrentIndex(format->findData("jpg"));
        require(gear->isEnabled(),"JPEG settings unavailable");
        auto editFormat=[&](bool accept,int value,bool jpeg){
            bool ok=false;
            QTimer::singleShot(0,&window,[&]{
                auto* dialog=window.findChild<QDialog*>("formatSettingsDialog");
                if(!dialog) return;
                if(jpeg) {
                    auto* quality=dialog->findChild<QSpinBox*>("preferenceQuality");
                    auto* slider=dialog->findChild<QSlider*>("preferenceQualitySlider");
                    if(quality && slider) {
                        const int saved=QSettings().value("quality",95).toInt();
                        const bool initial=quality->value()==saved && slider->value()==saved &&
                            quality->minimum()==1 && quality->maximum()==100 && quality->suffix()==" %" &&
                            slider->minimum()==1 && slider->maximum()==100 &&
                            slider->orientation()==Qt::Horizontal && slider->singleStep()==1;
                        slider->setValue(1);
                        const bool sliderToField=quality->value()==1;
                        quality->setValue(100);
                        const bool fieldToSlider=slider->value()==100;
                        slider->setValue(value);
                        ok=initial && sliderToField && fieldToSlider && quality->value()==value;
                    }
                } else {
                    auto* compression=dialog->findChild<QCheckBox*>("tiffCompression");
                    if(compression) {
                        ok=compression->text()=="LZW compression (lossless)" &&
                            compression->isChecked()==(QSettings().value("tiffCompression",1).toInt()==1);
                        compression->setChecked(value==1);
                    }
                }
                if(accept) dialog->accept(); else dialog->reject();
            });
            gear->click();
            require(ok && previewRequests==before && !isPreview() && color->isEnabled(),"Format popup or preview interlock");
        };
        editFormat(false,70,true);
        require(QSettings().value("quality").toInt()==95,"JPEG cancel persisted");
        editFormat(true,80,true);
        require(QSettings().value("quality").toInt()==80,"JPEG setting not persisted");
        if(format->findData("tif")>=0) {
            format->setCurrentIndex(format->findData("tif"));
            require(gear->isEnabled(),"TIFF settings unavailable");
            editFormat(false,0,false);
            require(QSettings().value("tiffCompression").toInt()==1,"TIFF cancel persisted");
            editFormat(true,0,false);
            require(QSettings().value("tiffCompression").toInt()==0,"TIFF setting not persisted");
            editFormat(true,1,false);
            require(QSettings().value("tiffCompression").toInt()==1,"TIFF LZW not restored");
        }
        format->setCurrentIndex(format->findData("png"));
        require(!gear->isEnabled(),"PNG settings enabled");
        confirmed=false;
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=window.findChild<QMessageBox*>("confirmOverwrite");
            if(dialog) { confirmed=true; dialog->button(QMessageBox::Yes)->click(); }
        });
        gray->click(); until([&]{return color->isEnabled();},"Approved overwrite failed");
        require(confirmed && QImage(path).format()==QImage::Format_Grayscale8 &&
                QDir(output).entryList(QDir::Files)==QStringList{"W1a.png"},"Approved literal replacement");
        numbering->setChecked(true);
        require(QSettings().value("automaticNumbering").toBool() &&
                qobject_cast<QStandardItemModel*>(rotation->model())->item(4)->isEnabled(),"Numbering not restored");
        color->click(); until([&]{return color->isEnabled() && QFileInfo::exists(QDir(output).filePath("W1a0001.png"));},"Numbering after literal mode");
        std::cout<<"Output settings and literal names passed\n";
    } else if(app.arguments().contains("--legacy-tone") || app.arguments().contains("--persisted-tone")) {
        const bool legacy=app.arguments().contains("--legacy-tone");
        QSettings settings;
        require(settings.value("color/gamma").toInt()==(legacy?120:400) &&
                settings.value("color/brightness").toInt()==(legacy?15:-20) &&
                settings.value("color/contrast").toInt()==(legacy?35:50) &&
                settings.value("color/saturation").toInt()==(legacy?0:25) &&
                settings.value("gray/gamma").toInt()==(legacy?200:1) &&
                settings.value("gray/brightness").toInt()==(legacy?0:-10) &&
                settings.value("gray/contrast").toInt()==(legacy?0:20),"Tone migration or persistence");
        require(settings.value("threshold").toInt()==111 && !settings.value("adaptiveThreshold").toBool() &&
                !settings.contains("digits") && settings.value("automaticNumbering").toBool() && settings.value("rotation").toInt()==4 &&
                settings.value("folder").toString()==output && selectedCrop()==QRectF(1,2,30,40),"Migration changed unrelated settings");
        require(next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Migration or manual preview consumed a page number");
        std::cout<<"Tone migration or versioned preferences passed\n";
    } else if(app.arguments().contains("--legacy-threshold") ||
              app.arguments().contains("--legacy-default-threshold") ||
              app.arguments().contains("--persisted-manual") ||
              app.arguments().contains("--persisted-automatic")) {
        const bool automaticPreference=app.arguments().contains("--legacy-default-threshold") ||
                                       app.arguments().contains("--persisted-automatic");
        const int expected=(app.arguments().contains("--legacy-threshold") ||
                            app.arguments().contains("--persisted-automatic"))?110:128;
        require(QSettings().value("threshold").toInt()==expected &&
                QSettings().value("adaptiveThreshold").toBool()==automaticPreference,
                "Legacy threshold or persisted method migration failed");
        bool ok=false;
        openPreferences([&](QDialog* dialog){
            auto* categories=dialog->findChild<QListWidget*>("preferenceCategories");
            auto* autoRadio=dialog->findChild<QRadioButton*>("preferenceThresholdAutomatic");
            auto* manualRadio=dialog->findChild<QRadioButton*>("preferenceThresholdManual");
            auto* field=dialog->findChild<QSpinBox*>("preferenceThreshold");
            if(categories && autoRadio && manualRadio && field) {
                categories->setCurrentRow(2);
                adaptiveSupported=autoRadio->isEnabled();
                const bool automatic=adaptiveSupported && automaticPreference;
                ok=field->value()==expected && field->isEnabled()!=automatic &&
                    autoRadio->isChecked()==automatic && manualRadio->isChecked()!=automatic;
            }
            dialog->reject();
        });
        require(ok,"Migrated preferences not displayed correctly");
        require(expectedAdaptive.isEmpty() || adaptiveSupported==(expectedAdaptive=="1"),"Unexpected GUI capability");
        bw->click(); until([&]{return next()==2 && color->isEnabled();},"Migrated binary scan failed");
        const bool automatic=adaptiveSupported && automaticPreference;
        require(adaptiveSets==(adaptiveSupported?1:0) && (!adaptiveSupported || lastAdaptive==int(automatic)),"Migrated method not applied");
        require(thresholdSets==(automatic?0:1) && (automatic || lastThreshold==expected),"Migrated manual threshold not applied");
        std::cout<<"Legacy or persisted B&W settings passed\n";
    } else {
        require(next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Manual preview consumed a page number");
        auto* formLabel=qobject_cast<QLabel*>(resolutionForm->labelForField(colorDpi));
        require(formLabel!=nullptr,"Missing reference label");
        info->ensurePolished();
        formLabel->ensurePolished();
        require(info->font().family()==formLabel->font().family() &&
                info->font().pointSizeF()==formLabel->font().pointSizeF() &&
                info->font().pixelSize()==formLabel->font().pixelSize() &&
                info->font().weight()==formLabel->font().weight() &&
                info->font().italic()==formLabel->font().italic() &&
                info->palette().color(QPalette::WindowText)==formLabel->palette().color(QPalette::WindowText),
                "Footer typography differs from form labels");
        const QStringList presets{"100", "200", "300", "600"};
        for (int mode = 0; mode < 3; ++mode) {
            auto* dpi = widget<QComboBox>(window, qPrintable(QString("dpi%1").arg(mode)));
            require(dpi->currentText() == "300" && dpi->isEditable(), "Default resolution or editability");
            for (const QString& custom : {QStringLiteral("150"), QStringLiteral("400"), QStringLiteral("1200"), QStringLiteral("300")}) {
                dpi->setEditText(custom);
                require(dpi->lineEdit()->hasAcceptableInput(), "Valid custom DPI rejected");
                require(QMetaObject::invokeMethod(dpi->lineEdit(), "editingFinished"), "Cannot commit DPI edit");
                require(dpi->currentText() == custom && QSettings().value(QString("dpi/%1").arg(mode)).toInt() == custom.toInt(),
                        "Custom resolution not preserved");
                QStringList items;
                for (int i = 0; i < dpi->count(); ++i) items << dpi->itemText(i);
                require(items == presets, "Unexpected resolution presets or insertion of custom resolution");
            }
        }
        // Preferences acquire a source once; subsequent edits are transactional.
        bool matchingCancelIcon=false, navigationOk=false;
        auto editPreferences=[&](bool accept,int threshold,bool restore=false){
            matchingCancelIcon=false;
            navigationOk=false;
            openPreferences([&](QDialog* dialog){
                auto* buttons=dialog->findChild<QDialogButtonBox*>();
                auto* preferenceCancel=buttons ? buttons->button(QDialogButtonBox::Cancel) : nullptr;
                if(preferenceCancel) {
                    const auto size=preferenceCancel->iconSize();
                    const auto expected=preferenceCancel->icon().pixmap(size);
                    matchingCancelIcon=!expected.isNull() && cancel->iconSize()==size &&
                        cancel->icon().pixmap(size).toImage()==expected.toImage();
                }
                auto* categories=dialog->findChild<QListWidget*>("preferenceCategories");
                auto* pages=dialog->findChild<QStackedWidget*>("preferencePages");
                auto* thresholdBox=dialog->findChild<QSpinBox*>("preferenceThreshold");
                auto* autoRadio=dialog->findChild<QRadioButton*>("preferenceThresholdAutomatic");
                auto* manualRadio=dialog->findChild<QRadioButton*>("preferenceThresholdManual");
                auto* slider=dialog->findChild<QSlider*>("preferenceThresholdSlider");
                if(!categories || !pages || !thresholdBox || !autoRadio || !manualRadio || !slider || !buttons ||
                   categories->count()!=3 || pages->count()!=3) {
                    dialog->reject();
                    return;
                }
                bool ok=dialog->windowTitle()=="Settings" && categories->currentRow()==0 && pages->currentIndex()==0 &&
                    categories->item(0)->text()=="Color" && categories->item(1)->text()=="Grayscale" &&
                    categories->item(2)->text()=="Black and white" &&
                    !categories->item(0)->icon().pixmap(20,20).isNull() &&
                    !categories->item(1)->icon().pixmap(20,20).isNull() &&
                    !dialog->findChild<QSpinBox*>("preferenceDigits") && !dialog->findChild<QSpinBox*>("preferenceQuality") && !thresholdBox->isVisible();
                for(auto* panel:pages->findChildren<QGroupBox*>())
                    ok=ok && panel->title().isEmpty();
                // Check the actual layout at its minimum size, not only the
                // requested spacing: all three pages share the field column.
                const QSize normalSize=dialog->size();
                dialog->resize(dialog->minimumSizeHint());
                int fieldX=-1;
                for(int pageIndex=0;pageIndex<pages->count();++pageIndex) {
                    categories->setCurrentRow(pageIndex);
                    QApplication::processEvents();
                    for(auto* form:pages->currentWidget()->findChildren<QFormLayout*>()) {
                        for(int row=0;row<form->rowCount();++row) {
                            auto* labelItem=form->itemAt(row,QFormLayout::LabelRole);
                            auto* fieldItem=form->itemAt(row,QFormLayout::FieldRole);
                            if(!labelItem || !fieldItem) continue;
                            auto* label=qobject_cast<QLabel*>(labelItem->widget());
                            auto* field=fieldItem->widget();
                            if(!label || !field) { ok=false; continue; }
                            const int left=label->mapTo(dialog,QPoint(0,0)).x();
                            const int right=field->mapTo(dialog,QPoint(0,0)).x();
                            if(fieldX<0) fieldX=right;
                            ok=ok && !label->wordWrap() && label->width()>=label->sizeHint().width() &&
                                right-left-label->width()>=16 && right==fieldX;
                        }
                    }
                }
                auto* modeLabel=dialog->findChild<QLabel*>("preferenceThresholdModeLabel");
                ok=ok && modeLabel && modeLabel->text()=="Threshold mode";
                dialog->resize(normalSize);
                categories->setCurrentRow(0);
                QTest::mouseClick(categories->viewport(),Qt::LeftButton,Qt::NoModifier,
                                  categories->visualItemRect(categories->item(2)).center());
                ok=ok && pages->currentIndex()==2 && thresholdBox->isVisible();
                adaptiveSupported=autoRadio->isEnabled();
                const bool automatic=adaptiveSupported && QSettings().value("adaptiveThreshold").toBool();
                ok=ok && (expectedAdaptive.isEmpty() || adaptiveSupported==(expectedAdaptive=="1")) &&
                    autoRadio->isChecked()==automatic && manualRadio->isChecked()!=automatic && thresholdBox->isEnabled()!=automatic &&
                    slider->isEnabled()!=automatic && thresholdBox->value()==QSettings().value("threshold").toInt();
                ok=ok && autoRadio->isVisible() && manualRadio->isVisible() &&
                    autoRadio->text()=="Automatic" && manualRadio->text()=="Manual" &&
                    manualRadio->isEnabled() && autoRadio->geometry().bottom()<manualRadio->geometry().top();
                const auto thresholdGeometry=thresholdBox->geometry();
                const auto sliderGeometry=slider->geometry();
                QTest::mouseClick(manualRadio,Qt::LeftButton,Qt::NoModifier,QPoint(6,manualRadio->height()/2));
                ok=ok && manualRadio->isChecked() && !autoRadio->isChecked() &&
                    thresholdBox->isEnabled() && slider->isEnabled();
                slider->setValue(threshold);
                ok=ok && thresholdBox->value()==threshold;
                if(adaptiveSupported) {
                    manualRadio->setFocus();
                    QTest::keyClick(manualRadio,Qt::Key_Up);
                    ok=ok && autoRadio->isChecked() && !manualRadio->isChecked() &&
                        !thresholdBox->isEnabled() && !slider->isEnabled() && thresholdBox->value()==threshold &&
                        thresholdBox->geometry()==thresholdGeometry && slider->geometry()==sliderGeometry;
                    QTest::keyClick(autoRadio,Qt::Key_Down);
                    ok=ok && manualRadio->isChecked() && !autoRadio->isChecked() && thresholdBox->isEnabled();
                }
                QTest::keyClick(categories,Qt::Key_Home);
                ok=ok && pages->currentIndex()==0;
                QTest::keyClick(categories,Qt::Key_End);
                ok=ok && pages->currentIndex()==pages->count()-1 && thresholdBox->isVisible() &&
                    thresholdBox->value()==threshold;
                auto* colorGamma=dialog->findChild<QDoubleSpinBox*>("colorGamma");
                auto* grayGamma=dialog->findChild<QDoubleSpinBox*>("grayGamma");
                auto* saturation=dialog->findChild<QSpinBox*>("colorSaturation");
                if(!colorGamma || !grayGamma || !saturation) { dialog->reject(); return; }
                // The first Settings request provides both comparisons from one raw preview.
                for(const auto& name:{QStringLiteral("color"),QStringLiteral("gray")}) {
                    auto* original=dialog->findChild<QLabel*>(name+"ToneOriginal");
                    auto* adjusted=dialog->findChild<QLabel*>(name+"ToneAdjusted");
                    ok=ok && original && adjusted && !original->pixmap().isNull() && !adjusted->pixmap().isNull();
                }
                // Both comparison panels must share the category list's bottom
                // edge at the normal size and after vertical resizing.
                for(const QSize& size:{normalSize,normalSize+QSize(0,60)}) {
                    dialog->resize(size);
                    for(int row=0;row<2;++row) {
                        categories->setCurrentRow(row);
                        QApplication::processEvents();
                        auto* original=dialog->findChild<QLabel*>(row==0?"colorToneOriginal":"grayToneOriginal");
                        auto* comparison=original?qobject_cast<QGroupBox*>(original->parentWidget()):nullptr;
                        ok=ok && comparison && comparison->isVisible() &&
                            comparison->mapTo(dialog,QPoint(0,comparison->height())).y()==
                            categories->mapTo(dialog,QPoint(0,categories->height())).y();
                    }
                }
                dialog->resize(normalSize);
                categories->setCurrentRow(0);
                QApplication::processEvents();
                ok=ok && colorGamma->isVisible() && !grayGamma->isVisible();
                auto* colorBrightness=dialog->findChild<QSpinBox*>("colorBrightness");
                auto* colorContrast=dialog->findChild<QSpinBox*>("colorContrast");
                ok=ok && colorBrightness && colorContrast &&
                    colorGamma->size()==colorBrightness->size() &&
                    colorGamma->size()==colorContrast->size() && colorGamma->size()==saturation->size();
                auto* gammaSlider=colorGamma->parentWidget()->findChild<QSlider*>();
                ok=ok && gammaSlider && colorGamma->minimum()==0.01 && colorGamma->maximum()==4.0 &&
                    grayGamma->minimum()==0.01 && grayGamma->maximum()==4.0;
                if(gammaSlider) {
                    gammaSlider->setValue(1);
                    ok=ok && colorGamma->value()==0.01;
                    colorGamma->setValue(4.0);
                    ok=ok && gammaSlider->value()==400;
                }
                colorGamma->setValue(1.75);
                saturation->setValue(-25);
                categories->setCurrentRow(1);
                ok=ok && grayGamma->isVisible() && !saturation->isVisible();
                grayGamma->setValue(2.0);
                categories->setCurrentRow(0);
                ok=ok && colorGamma->value()==1.75 && grayGamma->value()==2.0 && saturation->value()==-25;
                if(restore) {
                    buttons->button(QDialogButtonBox::RestoreDefaults)->click();
                    ok=ok && colorGamma->value()==1.2 && grayGamma->value()==2.0 && saturation->value()==0 &&
                        colorBrightness->value()==15 && colorContrast->value()==35;
                    ok=ok && thresholdBox->value()==129 && autoRadio->isChecked()==adaptiveSupported && manualRadio->isChecked()!=adaptiveSupported &&
                        thresholdBox->isEnabled()!=adaptiveSupported;
                }
                navigationOk=ok;
                buttons->button(accept?QDialogButtonBox::Ok:QDialogButtonBox::Cancel)->click();
            });
            require(matchingCancelIcon,"Scan and Preferences cancel icons differ");
            require(navigationOk,"Preference category navigation, staging or reset failed");
        };
        require(QSettings().value("threshold").toInt()==129 && QSettings().value("adaptiveThreshold").toBool(),"New defaults incorrect");
        const auto persistedCrop=selectedCrop();
        editPreferences(false,100);
        require(previewRequests==1 && isPreview() && selectedCrop()==persistedCrop,
                "Automatic Settings preview did not preserve crop or was not acquired once");
        const auto defaultPreview=imageView->grab().toImage();
        require(QSettings().value("adaptiveThreshold").toBool(),"Cancel changed method");
        require(!QSettings().contains("digits") && QSettings().value("quality").toInt()==95,"Cancelled preferences changed settings");
        require(QSettings().value("color/gamma").toInt()==120 && QSettings().value("gray/gamma").toInt()==200 && QSettings().value("color/brightness").toInt()==15 && QSettings().value("color/contrast").toInt()==35,"Cancelled tone settings changed");
        editPreferences(true,110);
        require(previewRequests==1 && selectedCrop()==persistedCrop && imageView->grab().toImage()!=defaultPreview,
                "Accepted settings did not update the existing preview");
        const auto changedPreview=imageView->grab().toImage();
        require(!QSettings().contains("digits") && QSettings().value("quality").toInt()==95 && QSettings().value("threshold").toInt()==110,"Preferences not committed");
        require(QSettings().value("color/gamma").toInt()==175 && QSettings().value("gray/gamma").toInt()==200 && QSettings().value("color/saturation").toInt()==-25,"Tone settings not committed");
        require(QSettings().value("adaptiveThreshold").toBool()!=adaptiveSupported,"Manual choice not staged or fallback lost preference");
        editPreferences(false,90,true);
        require(previewRequests==1 && imageView->grab().toImage()==changedPreview,
                "Cancelled settings changed the main preview");
        require(QSettings().value("adaptiveThreshold").toBool()!=adaptiveSupported,"Cancelled reset changed method");
        require(!QSettings().contains("digits") && QSettings().value("quality").toInt()==95 && QSettings().value("threshold").toInt()==110,"Cancelled restore changed settings");
        require(QSettings().value("color/gamma").toInt()==175 && QSettings().value("gray/gamma").toInt()==200,"Cancelled restore changed tones");
        editPreferences(true,90,true);
        require(!QSettings().contains("digits") && QSettings().value("quality").toInt()==95 && QSettings().value("threshold").toInt()==129 && QSettings().value("adaptiveThreshold").toBool(),"Restore defaults not committed");
        require(QSettings().value("color/gamma").toInt()==120 && QSettings().value("gray/gamma").toInt()==200 && QSettings().value("color/brightness").toInt()==15 && QSettings().value("color/contrast").toInt()==35 && QSettings().value("color/saturation").toInt()==0,"Tone defaults not committed");
        require(previewRequests==1 && imageView->grab().toImage()==defaultPreview && selectedCrop()==persistedCrop &&
                QDir(output).entryList(QDir::Files).isEmpty() && next()==1,
                "Restoring settings compounded corrections, reacquired or saved a page");
        color->click(); until([&]{return next()==2 && color->isEnabled();},"Color scan not saved");
        require(spinnerIdle() && info->text().contains("scan_0001.png") && info->text().contains("300 dpi"),"Missing saved image metadata or stale progress");
        // 30 x 40 mm at 300 dpi, truncated to 354 x 472 simulated pixels.
        QImage first(file(1)); require(first.size()==QSize(354,472),"Saved scan did not use the persisted crop");
        require(qRound(first.dotsPerMeterX()*0.0254)==300,"DPI metadata");
        require(!isPreview() && imageView->hasCachedImage(),"Saved page did not select page view");
        require(rotateRight->isEnabled(),"Rotation not enabled after save");
        requireZoomEnabled(true);
        const auto originalWindowSize=window.size();
        rotateRight->click(); until([&]{return color->isEnabled();},"Manual rotation failed");
        require(QImage(file(1))==first.transformed(QTransform().rotate(90)),"Saved page not rotated right");
        require(next()==2 && window.size()==originalWindowSize,"Rotation changed numbering or window size");
        rotateRight->click(); until([&]{return color->isEnabled();},"Second right rotation failed");
        require(QImage(file(1))==first.transformed(QTransform().rotate(180)),"Two quarter-turns did not rotate page 180 degrees");
        rotateLeft->click(); until([&]{return color->isEnabled();},"First return rotation failed");
        rotateLeft->click(); until([&]{return color->isEnabled();},"Second return rotation failed");
        require(QImage(file(1))==first,"Repeated rotation changed image pixels");
        rotateLeft->click(); until([&]{return color->isEnabled();},"Left rotation failed");
        rotateRight->click(); until([&]{return color->isEnabled();},"Inverse rotation failed");
        require(QImage(file(1))==first,"Inverse rotation changed image pixels");
        // All page navigation remains functional after acquisition.
        auto wheel=[](book::ImageView* view, int delta) {
            const QPoint center=view->rect().center();
            QWheelEvent event(center,view->mapToGlobal(center),QPoint(),QPoint(0,delta),
                              Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
            QApplication::sendEvent(view,&event);
        };
        const auto fittedPage=imageView->grab().toImage();
        toolbarButton(window,"zoomIn")->click();
        require(imageView->grab().toImage()!=fittedPage,"Zoom in did not change page");
        const auto enlarged=imageView->grab().toImage();
        toolbarButton(window,"zoomOut")->click();
        require(imageView->grab().toImage()!=enlarged,"Zoom out did not change page");
        toolbarButton(window,"zoomActual")->click();
        require(imageView->grab().toImage()!=fittedPage,"100% did not change page");
        toolbarButton(window,"zoomFit")->click();
        require(imageView->grab().toImage()==fittedPage,"Fit did not restore page");
        wheel(imageView,120);
        const auto zoomedPage=imageView->grab().toImage();
        require(zoomedPage!=fittedPage,"Mouse wheel did not zoom page");
        const QPoint pageCenter=imageView->rect().center();
        QTest::mousePress(imageView,Qt::LeftButton,Qt::NoModifier,pageCenter);
        QTest::mouseMove(imageView,pageCenter+QPoint(25,30));
        QTest::mouseRelease(imageView,Qt::LeftButton,Qt::NoModifier,pageCenter+QPoint(25,30));
        require(imageView->grab().toImage()!=zoomedPage,"Left drag did not pan page");
        preview->click(); require(spinnerActive(),"Preview progress not shown"); requireZoomEnabled(false);
        until([&]{return color->isEnabled();},"Preview failed");
        require(selectedCrop()==persistedCrop,"Manual preview discarded the selection");
        const int beforeFullArea=previewRequests.load();
        require(fullArea->isEnabled(),"Full-area context action unavailable");
        fullArea->trigger();
        require(!fullArea->isEnabled() && previewRequests==beforeFullArea,"Full-area selection reacquired or remained enabled");
        const QRectF fullCrop=selectedCrop();
        require(next()==2 && isPreview() && !rotateRight->isEnabled() &&
                fullCrop.width()>215 && fullCrop.height()>297 &&
                info->text()==QString("Scan area: %1 × %2 mm").arg(fullCrop.width(),0,'f',1).arg(fullCrop.height(),0,'f',1),
                "Full-area selection did not reset crop, show dimensions or preserve numbering");
        requireZoomEnabled(false);
        auto* view=widget<book::ImageView>(window,"imageView");
        // Preview must remain fitted even if a command reaches ImageView directly.
        const auto fitImage = view->grab().toImage();
        for (const char* name : {"zoomIn", "zoomOut", "zoomFit", "zoomActual"})
            toolbarButton(window,name)->click();
        view->zoom(1.25);
        require(view->grab().toImage()==fitImage,"Direct zoom changed preview");
        view->actualSize();
        require(view->grab().toImage()==fitImage,"Direct actual size changed preview");
        view->fit();
        wheel(view, 120);
        require(view->grab().toImage()==fitImage,"Wheel up changed preview");
        wheel(view, -120);
        require(view->grab().toImage()==fitImage,"Wheel down changed preview");
        for (auto button : {Qt::MiddleButton, Qt::RightButton}) {
            const QPoint center = view->rect().center();
            QTest::mousePress(view,button,Qt::NoModifier,center);
            QTest::mouseMove(view,center+QPoint(25,30));
            QTest::mouseRelease(view,button,Qt::NoModifier,center+QPoint(25,30));
        }
        require(view->grab().toImage()==fitImage && selectedCrop()==fullCrop && next()==2,
                "Preview navigation changed the fitted image, crop or numbering");
        // Automatic fit survives a window resize, without changing the crop.
        window.resize(originalWindowSize + QSize(80,60));
        QTest::qWait(20);
        require(selectedCrop()==fullCrop && view->grab().toImage().size()!=fitImage.size(),
                "Window resize changed crop or did not resize preview viewport");
        window.resize(originalWindowSize);
        QTest::qWait(20);
        require(view->grab().toImage()==fitImage,"Preview did not return to fitted geometry");
        // Resize the full-platen rectangle from its bottom-right corner.
        // The simulation preview is 850 x 1170 pixels at 100 dpi.
        const double scale=std::min(double(view->width()-8)/850,double(view->height()-8)/1170);
        const QPointF offset((view->width()-850*scale)/2,(view->height()-1170*scale)/2);
        const QPoint edge(qRound(offset.x()+850*scale),qRound(offset.y()+1170*scale));
        const QPoint target(qRound(offset.x()+45*850*scale/fullCrop.width()),
                            qRound(offset.y()+50*1170*scale/fullCrop.height()));
        QTest::mousePress(view,Qt::LeftButton,Qt::NoModifier,edge);
        QTest::mouseMove(view,target);
        QTest::qWait(20);
        require(selectedCrop()==fullCrop && info->text().startsWith("Scan area: ") &&
                !info->text().contains(QString::number(fullCrop.width(),'f',1)),"Crop footer or persistence before release");
        QTest::mouseRelease(view,Qt::LeftButton,Qt::NoModifier,target);
        const auto edited=selectedCrop();
        require(edited.width()>40 && edited.width()<50 && edited.height()>45 && edited.height()<55,
                "Crop resize was not persisted");
        require(info->text()==QString("Scan area: %1 × %2 mm").arg(edited.width(),0,'f',1).arg(edited.height(),0,'f',1),
                "Incorrect crop footer");
        const auto selectedImage=view->grab().toImage();
        const auto selectedInfo=info->text();
        preview->click(); cancel->click();
        until([&]{return color->isEnabled();},"Cancelled preview did not finish");
        require(selectedCrop()==edited && info->text()==selectedInfo && view->grab().toImage()==selectedImage,
                "Cancelled preview lost selection or previous view");
        requireZoomEnabled(false);
        gray->click(); until([&]{return next()==3 && color->isEnabled();},"Gray scan not saved");
        require(QImage(file(2)).width()>first.width(),"Edited crop was not used by scan");
        requireZoomEnabled(true);
        bw->click(); until([&]{return next()==4 && color->isEnabled();},"B&W scan not saved");
        require(adaptiveSets==(adaptiveSupported?1:0) && (!adaptiveSupported || lastAdaptive==1),"Default adaptive request not applied");
        require(thresholdSets==(adaptiveSupported?0:1) && (adaptiveSupported || lastThreshold==129),"Default threshold or legacy fallback incorrect");
        QImage mono(file(3)); require(!mono.isNull() && mono.depth()==1,"B&W format not packed");
        remove->click(); until([&]{return next()==3 && color->isEnabled();},"Delete did not roll back number");
        require(!QFile::exists(file(3)) && !remove->isEnabled() && !imageView->hasCachedImage(),"Deleted page still present or repeated deletion enabled");
        // The last page is gone; the selection remains available for the next scan.
        requireZoomEnabled(false);
        require(selectedCrop()==edited,"Deletion changed the crop");
        bw->click(); until([&]{return next()==4 && color->isEnabled();},"Rescan failed");
        require(QImage(file(3))==mono,"Rescan did not preserve orientation");
        requireZoomEnabled(true);
        color->click(); cancel->click(); until([&]{return color->isEnabled();},"Cancel did not finish");
        require(next()==4 && !QFile::exists(file(4)),"Cancellation committed a page");
        // External additions and deletions while the app stays open must
        // be discovered before every acquisition, including a lower gap.
        require(QFile::copy(file(1),file(4)) && QFile::remove(file(3)),"External gap fixture");
        bw->click(); until([&]{return QFile::exists(file(3)) && color->isEnabled();},"External deletion gap not filled");
        require(next()==5 && QImage(file(3))==mono && QImage(file(4))==first,
                "Gap rotation, next number or existing page incorrect");
        remove->click(); until([&]{return !QFile::exists(file(3)) && color->isEnabled();},"Delete did not target the most recent acquisition");
        require(QImage(file(4))==first && next()==3,"Delete removed a higher-numbered file");
        bw->click(); until([&]{return QFile::exists(file(3)) && color->isEnabled();},"Gap rescan failed");
        require(next()==5 && QImage(file(3))==mono,"Gap rescan changed orientation or numbering");
        require(QFile::remove(file(3)),"External deletion of eligible page fixture");
        remove->click();
        until([&]{return color->isEnabled();},"Already removed page did not return to Ready");
        require(!window.findChild<QMessageBox*>("operationError") && !remove->isEnabled() &&
                !rotateRight->isEnabled() && !imageView->hasCachedImage() && selectedCrop()==edited &&
                next()==3 && QImage(file(4))==first,"External deletion did not clear eligibility or preserved state");
        bw->click();
        until([&]{return QFile::exists(file(3)) && color->isEnabled();},"Externally deleted page number was not reused");
        require(next()==5 && QImage(file(3))==mono,"External deletion/rescan changed rotation or number");
        require(QFile::copy(file(1),file(8)),"External higher-number fixture");
        color->click(); until([&]{return QFile::exists(file(5)) && color->isEnabled();},"Lowest free number not used after gap");
        require(QImage(file(1))==first && QImage(file(8))==first && next()==6,"Existing file overwritten or stale counter used");
        remove->click(); until([&]{return !QFile::exists(file(5)) && color->isEnabled();},"Delete after external file failed");
        // Switching encoders starts or resumes only that encoder's sequence.
        const auto jpeg1=QDir(output).filePath("scan_0001.jpg");
        const auto jpeg2=QDir(output).filePath("scan_0002.jpg");
        format->setCurrentIndex(format->findData("jpg"));
        require(next()==1 && !remove->isEnabled(),"New format did not reset numbering or eligibility");
        color->click();
        until([&]{return QFile::exists(jpeg1) && color->isEnabled();},"First JPEG not saved");
        require(!QImage(jpeg1).isNull() && next()==2,"Invalid first JPEG or next number");
        format->setCurrentIndex(format->findData("png"));
        require(next()==5 && !remove->isEnabled(),"PNG sequence or deletion eligibility not restored");
        format->setCurrentIndex(format->findData("jpg"));
        require(next()==2 && !remove->isEnabled(),"JPEG sequence not resumed");
        color->click();
        until([&]{return QFile::exists(jpeg2) && color->isEnabled();},"Second JPEG not saved");
        remove->click();
        until([&]{return !QFile::exists(jpeg2) && color->isEnabled();},"JPEG deletion failed");
        require(next()==2 && QFile::exists(jpeg1) && QImage(file(8))==first,"JPEG deletion affected other pages");
        color->click();
        until([&]{return QFile::exists(jpeg2) && color->isEnabled();},"JPEG rescan did not reuse number");
        format->setCurrentIndex(format->findData("png"));
        require(next()==5 && !remove->isEnabled(),"JPEG rescan affected PNG sequence");
        prefix->setText("book_"); require(next()==1 && !remove->isEnabled(),"New prefix did not reset numbering");
        require(colorDpi->isEditable() && colorDpi->findText("600")>=0,"Resolution presets missing");
        colorDpi->setEditText("325"); color->click();
        until([&]{return next()==2 && color->isEnabled();},"Custom resolution scan failed");
        const QImage custom(QDir(output).filePath("book_0001.png"));
        require(!custom.isNull() && qRound(custom.dotsPerMeterX()*0.0254)==325,"Custom resolution was not used");
        prefix->setText("scan_"); require(next()==5,"Returning to an existing prefix did not discover next number");
        colorDpi->setCurrentIndex(colorDpi->findText("300"));
        const auto failure=dir.filePath("failure"); require(QDir().mkpath(failure),"Failure fixture directory");
        folder->setText(failure); require(next()==1,"New folder did not reset numbering");
        {
            StartReturnGate gate;
            color->click();
            until([&]{return startReturnWaiting && info->text().contains("scan_0001.png");},
                  "Output path not prepared at scan gate", 10000);
            require(QDir().rmdir(failure),"Cannot remove fixture directory");
        } // Release the frontend before it reads the frame or starts saving.
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Save failure did not show error dialog");
        require(!startGateTimedOut,"Scan gate timed out before destination removal");
        require(!cancel->isVisible() && !cancel->isEnabled() && spinnerIdle() && retry->isVisible(),"Save error did not retain page or hide progress/cancel");
        window.close();
        until([&]{auto* warning=window.findChild<QMessageBox*>("operationError");
                  return warning && warning->text().contains("Retry or discard");},
              "Close during save error did not preserve the pending page");
        require(window.isVisible() && exit.isEmpty() && retry->isVisible(),"Close abandoned an unsaved page");
        window.findChild<QMessageBox*>("operationError")->accept();
        require(next()==1 && !color->isEnabled(),"Save error advanced number or enabled scan");
        require(QDir().mkpath(failure),"Cannot repair failure fixture"); retry->click();
        until([&]{return next()==2 && color->isEnabled();},"Retry did not save pending image");
        require(QFile::exists(QDir(failure).filePath("scan_0001.png")),"Retry file missing");
        // External replacement is a deliberate stress fixture for the
        // dedicated-directory policy, not a supported editing workflow.
        const auto replaced = QDir(failure).filePath("scan_0001.png");
        require(QFile::remove(replaced) && QFile::copy(file(1), replaced), "External replacement fixture");
        remove->click();
        until([&]{return !QFile::exists(replaced) && color->isEnabled();}, "Changed last page was not deleted");
        require(next()==1 && !remove->isEnabled() && !imageView->hasCachedImage(), "Delete did not clear last page");
        require(!window.findChild<QMessageBox*>("operationError"), "Unexpected deletion error");
        color->click();
        until([&]{return QFile::exists(replaced) && color->isEnabled();}, "Deleted page number was not reused");
        const QImage cached(replaced);
        require(!cached.isNull() && QFile::remove(replaced) && QFile::copy(file(1),replaced), "Rotation replacement fixture");
        rotateRight->click();
        until([&]{return color->isEnabled();}, "Changed last page rotation failed");
        require(!window.findChild<QMessageBox*>("operationError") &&
                QImage(replaced)==cached.transformed(QTransform().rotate(90)) && next()==2,
                "Rotation did not replace changed page with cached pixels");
        preview->click(); until([&]{return color->isEnabled();},"Second full preview failed");
        require(selectedCrop()==edited && isPreview() && next()==2 && !rotateRight->isEnabled(),
                "New preview changed the edited crop or numbering");
        fullArea->trigger();
        require(selectedCrop()==fullCrop,"Full-area context action did not restore platen");
        requireZoomEnabled(false);
        // Capture neutral sources in both modes with identical geometry and orientation.
        widget<QComboBox>(window,"rotation")->setCurrentIndex(0);
        auto* grayDpi=widget<QComboBox>(window,"dpi1");
        grayDpi->setCurrentIndex(grayDpi->findText("300"));
        QTimer::singleShot(0,&window,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog) return;
            dialog->findChild<QDoubleSpinBox*>("colorGamma")->setValue(1.0);
            dialog->findChild<QSpinBox*>("colorBrightness")->setValue(0);
            dialog->findChild<QSpinBox*>("colorContrast")->setValue(0);
            dialog->findChild<QSpinBox*>("colorSaturation")->setValue(0);
            dialog->findChild<QDoubleSpinBox*>("grayGamma")->setValue(1.0);
            dialog->findChild<QSpinBox*>("grayBrightness")->setValue(0);
            dialog->findChild<QSpinBox*>("grayContrast")->setValue(0);
            dialog->accept();
        });
        preferences->click();
        color->click(); until([&]{return color->isEnabled() && next()==3;},"Full-area scan after preview failed");
        require(QImageReader(QDir(failure).filePath("scan_0002.png")).size()==QSize(2550,3510) && !isPreview(),
                "Full-area action did not restore full-area acquisition");
        const QImage rawColor(QDir(failure).filePath("scan_0002.png"));
        require(!rawColor.isNull(),"Neutral color scan missing");
        gray->click(); until([&]{return color->isEnabled() && next()==4;},"Neutral gray scan failed");
        const QImage rawGray(QDir(failure).filePath("scan_0003.png"));
        require(!rawGray.isNull() && rawGray.format()==QImage::Format_Grayscale8 &&
                rawGray.size()==QSize(2550,3510),"Neutral grayscale format or geometry");
        const auto cropBeforeSettings=selectedCrop();
        const int previewCount=previewRequests;
        bool comparisonOk=false;
        openPreferences([&](QDialog* dialog){
            auto* categories=dialog->findChild<QListWidget*>("preferenceCategories");
            auto* brightness=dialog->findChild<QSpinBox*>("colorBrightness");
            auto* grayBrightness=dialog->findChild<QSpinBox*>("grayBrightness");
            auto* original=dialog->findChild<QLabel*>("colorToneOriginal");
            auto* adjusted=dialog->findChild<QLabel*>("colorToneAdjusted");
            auto* grayOriginal=dialog->findChild<QLabel*>("grayToneOriginal");
            auto* grayAdjusted=dialog->findChild<QLabel*>("grayToneAdjusted");
            if(!categories || !brightness || !grayBrightness || !original || !adjusted || !grayOriginal || !grayAdjusted) { dialog->reject(); return; }
            // With an available sample, only the two image captions are shown.
            auto comparisonLabelsOk=[](QLabel* image){
                QStringList texts;
                for(auto* label:image->parentWidget()->findChildren<QLabel*>())
                    if(label->isVisible() && !label->text().isEmpty()) texts<<label->text();
                texts.sort();
                return texts==QStringList{"Adjusted","Original"};
            };
            categories->setCurrentRow(1);
            const bool grayComparisonOk=comparisonLabelsOk(grayOriginal) && !grayOriginal->pixmap().isNull() && !grayAdjusted->pixmap().isNull();
            categories->setCurrentRow(0);
            const auto source=original->pixmap().toImage();
            comparisonOk=grayComparisonOk && comparisonLabelsOk(original) && !source.isNull() && source==adjusted->pixmap().toImage();
            dialog->findChild<QDoubleSpinBox*>("colorGamma")->setValue(1.6);
            brightness->setValue(-20);
            dialog->findChild<QSpinBox*>("colorContrast")->setValue(50);
            dialog->findChild<QSpinBox*>("colorSaturation")->setValue(50);
            comparisonOk=comparisonOk && source==original->pixmap().toImage() && source!=adjusted->pixmap().toImage();
            dialog->findChild<QDoubleSpinBox*>("grayGamma")->setValue(1.8);
            grayBrightness->setValue(10);
            dialog->findChild<QSpinBox*>("grayContrast")->setValue(-25);
            dialog->accept();
        });
        require(comparisonOk && next()==4 && color->isEnabled() && previewRequests==previewCount+1 &&
                isPreview() && selectedCrop()==cropBeforeSettings &&
                QImage(QDir(failure).filePath("scan_0003.png"))==rawGray,
                "Settings after a saved page did not acquire a fresh preview or preserve the file and crop");
        const auto refreshedPreview=imageView->grab().toImage();
        openPreferences([&](QDialog* dialog){dialog->reject();});
        require(previewRequests==previewCount+1 && imageView->grab().toImage()==refreshedPreview && next()==4,
                "Reopening Settings did not reuse the newly displayed preview");
        color->click(); until([&]{return color->isEnabled() && next()==5;},"Adjusted color scan failed");
        const auto correctedColor=QImage(QDir(failure).filePath("scan_0004.png")).convertToFormat(QImage::Format_RGB888);
        auto expectedColor=rawColor.convertToFormat(QImage::Format_RGB888);
        const book::ToneCurve colorCurve({160,-20,50,50},true);
        for(int y=0;y<expectedColor.height();++y) colorCurve.applyRow(expectedColor.scanLine(y),expectedColor.width());
        require(correctedColor.size()==expectedColor.size(),"Adjusted color geometry");
        for(int y=0;y<expectedColor.height();++y)
            require(std::memcmp(expectedColor.constScanLine(y),correctedColor.constScanLine(y),size_t(expectedColor.width())*3)==0,"Color adjustment missing or applied twice");
        gray->click(); until([&]{return color->isEnabled() && next()==6;},"Adjusted gray scan failed");
        const QImage adjustedGray(QDir(failure).filePath("scan_0005.png"));
        require(!adjustedGray.isNull() && adjustedGray.format()==QImage::Format_Grayscale8 &&
                adjustedGray.size()==rawGray.size(),"Adjusted grayscale format or geometry");
        auto expectedGray=rawGray.copy();
        const book::ToneCurve grayCurve({180,10,-25,0},false);
        for(int y=0;y<expectedGray.height();++y) grayCurve.applyRow(expectedGray.scanLine(y),expectedGray.width());
        require(expectedGray!=rawGray,"Gray correction fixture has no effect");
        for(int y=0;y<expectedGray.height();++y)
            require(std::memcmp(expectedGray.constScanLine(y),adjustedGray.constScanLine(y),size_t(expectedGray.width()))==0,
                    "Gray adjustment missing, incorrect or applied twice");
        std::cout<<"GUI preview, scans, crop, deletion, retry, cancel and collision checks passed\n";
    }
    window.close(); until([&]{return !window.isVisible() && !exit.isEmpty();},"Scanner window did not close");
    require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
