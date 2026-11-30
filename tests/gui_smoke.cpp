/** @file
 * @brief Exercises the real GUI workflow against the isolated simulation backend.
 */
#include "MainWindow.h"
#include "UnixSignals.h"
#include <csignal>
#include <cstring>
#include <unistd.h>
#include <QApplication>
#include <QAction>
#include <QToolBar>
#include <QToolButton>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QImageReader>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <iostream>
#include <functional>
#include <stdexcept>

namespace {
// Test-only extension of the simulated busy status. Keep the real SANE calls,
// but hold the GUI interlock past simulated HOME (which takes no wall time).
std::atomic<bool> holdBusy{false};
std::atomic<int> busyReads{0}, buttonReads{0};
}
extern "C" SANE_Status __real_sane_control_option(SANE_Handle, SANE_Int, SANE_Action, void*, SANE_Int*);
extern "C" SANE_Status __wrap_sane_control_option(SANE_Handle handle, SANE_Int index,
                                                SANE_Action action, void* value, SANE_Int* info) {
    const auto status = __real_sane_control_option(handle, index, action, value, info);
    if (status == SANE_STATUS_GOOD && action == SANE_ACTION_GET_VALUE && value && index > 0) {
        const auto* descriptor = sane_get_option_descriptor(handle, index);
        if (descriptor && descriptor->name) {
            if (std::strcmp(descriptor->name, "scan-busy") == 0) {
                if (holdBusy.load()) *static_cast<SANE_Word*>(value) = SANE_TRUE;
                ++busyReads;
            } else if (std::strncmp(descriptor->name, "button-", 7) == 0) {
                ++buttonReads;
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
int main(int argc,char** argv) try {
    // A separate simulation state directory is mandatory. Never run this test on hardware.
    require(qEnvironmentVariableIsSet("OPTICBOOK4800_SIM_STATE_DIR"),"Simulation state directory required");
    book::initializePagePermissions();
    book::UnixSignals termination;
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("OpticBook4800Test"); QCoreApplication::setApplicationName("GuiSmoke");
    QTemporaryDir dir; require(dir.isValid(),"Temporary directory");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
    const auto output=dir.filePath("pages"); require(QDir().mkpath(output),"Output directory");
    // Synthetic persisted crop and odd-page rotation. A legacy next-number
    // setting must be ignored by automatic directory discovery.
    {
        QSettings settings; settings.setValue("folder",output); settings.setValue("crop",QRectF(1,2,30,40)); settings.setValue("rotation",4); settings.setValue("next",99); settings.sync();
    }
    app.setQuitOnLastWindowClosed(false);
    book::MainWindow window;
    termination.watch(window);
    QSignalSpy exit(&window, &book::MainWindow::exitRequested);
    require(!window.isVisible(), "Main window shown before scanner open");
    for (auto* button : window.findChildren<QPushButton*>())
        require(button->text() != "Connect scanner", "Connection button still present");
    if (app.arguments().contains("--startup-failure")) {
        until([&]{return window.findChild<QMessageBox*>("operationError") != nullptr;},
              "Startup error not shown");
        auto* message = window.findChild<QMessageBox*>("operationError");
        require(message->isVisible() && !window.isVisible() && exit.isEmpty(),
                "Startup error must be acknowledged before shutdown");
        require(message->text().contains("OpticBook 4800 not detected") &&
                message->text().contains("powered on") && message->text().contains("restart"),
                "Missing startup recovery guidance");
        message->accept();
        until([&]{return !exit.isEmpty();}, "Failed startup did not exit");
        require(exit.size() == 1 && exit.at(0).at(0).toInt() == 1 && !window.isVisible(),
                "Failed startup did not request a nonzero exit with the main window hidden");
        require(QDir(output).entryList(QDir::Files).isEmpty(), "Failed startup published a page");
        require(!QSettings().contains("geometry"), "Failed startup saved hidden window geometry");
        std::cout << "Startup failure and clean exit passed\n";
        return 0;
    }
    auto* color=toolbarButton(window,"scan0"); auto* gray=toolbarButton(window,"scan1"); auto* bw=toolbarButton(window,"scan2");
    auto* preview=toolbarButton(window,"acquirePreview"); auto* remove=toolbarButton(window,"deleteLast");
    auto* cancel=widget<QPushButton>(window,"cancelScan"); auto* retry=widget<QPushButton>(window,"retrySave");
    require(!window.findChild<QSpinBox*>("nextNumber"),"Manual number field still present"); auto* folder=widget<QLineEdit>(window,"outputFolder");
    auto* prefix=widget<QLineEdit>(window,"outputPrefix");
    auto next=[&]{return book::discoverNextNumber(folder->text(),prefix->text());};
    auto* activity=widget<QWidget>(window,"activitySpinner");
    auto* animation=activity->findChild<QTimer*>();
    require(animation && activity->size()==QSize(64,64) &&
            activity->testAttribute(Qt::WA_TransparentForMouseEvents), "Incorrect spinner geometry or input policy");
    auto spinnerActive=[&]{return activity->isVisible() && animation->isActive();};
    auto spinnerIdle=[&]{return !activity->isVisible() && !animation->isActive();};
    auto* info=widget<QLabel>(window,"imageInfo");
    auto* cropView=widget<QPushButton>(window,"cropView"); auto* pageView=widget<QPushButton>(window,"pageView");
    auto* colorDpi=widget<QComboBox>(window,"dpi0");
    auto* rotateLeft=toolbarButton(window,"rotate0");
    auto* rotateRight=toolbarButton(window,"rotate1");
    auto* preferences=toolbarButton(window,"preferences");
    auto file=[&](int n){return QDir(output).filePath(QString("scan_%1.png").arg(n,4,10,QChar('0')));};
    until([&]{return color->isEnabled();},"Scanner did not open");
    require(window.isVisible() && exit.isEmpty(), "Main window did not open after connection");
    require(!cropView->isEnabled() && !pageView->isEnabled(), "Startup acquired an image");
    require(spinnerIdle(),"Incorrect idle progress");
    // Test the actual action widgets, including icon rendering without an SVG plugin.
    auto* toolbar = widget<QToolBar>(window, "mainToolbar");
    require(toolbar->iconSize()==QSize(40,40) && toolbar->toolButtonStyle()==Qt::ToolButtonIconOnly &&
            window.toolBarArea(toolbar)==Qt::TopToolBarArea && !toolbar->isMovable() && !toolbar->isFloatable() && !toolbar->toggleViewAction()->isVisible(),
            "Incorrect toolbar placement or style");
    const QStringList expected{"zoomIn", "zoomOut", "zoomFit", "zoomActual", "|",
                               "rotate0", "rotate1", "|", "acquirePreview", "scan0", "scan1", "scan2",
                               "|", "deleteLast", "|", "preferences"};
    QStringList names;
    for (auto* action : toolbar->actions()) {
        if (action->isSeparator()) {
            names << "|";
            continue;
        }
        names << action->objectName();
        require(!action->toolTip().isEmpty() && !action->icon().pixmap(40,40).isNull() &&
                !action->icon().pixmap(40,40,QIcon::Disabled).isNull(), "Missing toolbar artwork or tooltip");
        require(!window.findChild<QPushButton*>(action->objectName()), "Duplicate legacy action button");
    }
    require(names==expected, "Incorrect toolbar order or grouping");
    require(!window.findChild<QPushButton*>("previewButton") &&
            !window.findChild<QAction*>("rotate2"), "Obsolete preview button or half-turn action");
    require(preview->isEnabled(), "Preview unavailable on empty startup view");
    auto requireZoomEnabled = [&](bool enabled) {
        for (const char* name : {"zoomIn", "zoomOut", "zoomFit", "zoomActual"}) {
            auto* button = toolbarButton(window, name);
            require(button->isEnabled() == enabled && button->defaultAction()->isEnabled() == enabled,
                    "Incorrect zoom action eligibility");
        }
    };
    requireZoomEnabled(false);

    if (app.arguments().contains("--return-success")) {
        // Hold only the reported software status; the underlying simulation
        // still runs its normal acquisition, EOF, save and HOME sequence.
        holdBusy.store(true);
        const int initialBusyReads = busyReads.load();
        color->click();
        until([&]{return QFile::exists(file(1)) && pageView->isChecked() &&
                        busyReads.load() > initialBusyReads;}, "Saved page did not enter busy interlock");
        const int initialButtonReads = buttonReads.load();
        const int returningReads = busyReads.load();
        until([&]{return busyReads.load() > returningReads;}, "Busy status not polled again");
        require(!color->isEnabled() && !gray->isEnabled() && !bw->isEnabled() &&
                !preview->isEnabled() && !remove->isEnabled() && !preferences->isEnabled() &&
                !rotateLeft->isEnabled() && toolbarButton(window,"zoomIn")->isEnabled(), "Incorrect commands during successful return");
        require(spinnerActive() && pageView->isEnabled() && info->text().contains("scan_0001.png"),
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
        until([&]{return cropView->isChecked() && busyReads.load() > beforePreview;}, "Preview did not enter busy interlock");
        require(!color->isEnabled() && !preview->isEnabled() && spinnerActive() && next()==2, "Preview return interlock or numbering");
        holdBusy.store(false);
        until([&]{return color->isEnabled();}, "Preview interlock did not clear");
        require(spinnerIdle(), "Spinner continued after preview release");
        std::cout << "Animated success and preview return interlocks passed\n";
    } else if (app.arguments().contains("--signal-scan")) {
        const auto gate = qEnvironmentVariable("OPTICBOOK4800_SIM_PREFIX_GATE");
        require(!gate.isEmpty(), "Missing signal prefix gate");
        widget<QPushButton>(window,"fullArea")->click();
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
        widget<QPushButton>(window,"fullArea")->click();
        color->click();
        require(spinnerActive() && info->text().startsWith("Scanning"), "No preparation activity");
        until([&]{return info->text().endsWith('%');},"No display before EOF");
        require(cancel->isEnabled() && spinnerActive() && next()==1,"Progress committed a page or hid cancellation");
        if (quarter) require(info->text().contains("p%1_%3_0001.png") &&
                             info->text().endsWith('%') && !info->text().endsWith("%2%"),
                             "Progress replaced a literal filename placeholder");
        require(!pageView->isEnabled() && !cropView->isEnabled(),"Cached view can replace partial scan");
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
                    !info->text().endsWith('%') && !pageView->isEnabled(),"Partial failure left a committed or transient page");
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
        require(spinnerActive(), "Spinner stopped at cancellation request");
        release();
        until([&]{return busyReads.load()>beforeCancel;}, "Cancelled scan did not enter return interlock");
        require(spinnerActive() && !color->isEnabled() && info->text()==metadata,
                "Cancellation return lost spinner, interlock or restored metadata");
        holdBusy.store(false);
        until([&]{return color->isEnabled();},"Progressive cancellation did not finish");
        require(spinnerIdle(), "Spinner continued after cancellation release");
        require(next()==2 && info->text()==metadata && pageView->isChecked() &&
                view->grab().toImage()==previous,"Cancellation did not restore cached view");
        require(!window.findChild<QMessageBox*>("operationError"),"Unexpected cancellation error");
        // A fresh preview is also progressive, unrotated and unnumbered.
        require(QFile::remove(gate),"Reset preview gate");
        preview->click();
        until([&]{return info->text().endsWith('%');},"Preview not progressive");
        release();
        until([&]{return color->isEnabled();},"Preview did not finish");
        require(spinnerIdle() && cropView->isChecked() && next()==2,"Preview consumed a number or lost crop view");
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
        auto* full = window.findChild<QPushButton*>("fullArea");
        require(full != nullptr, "Missing full-area control");
        full->click();
        widget<QComboBox>(window,"dpi1")->setEditText("600");
        gray->click();
        until([&]{return info->text().startsWith("Saving");}, "Did not observe save in progress");
        require(spinnerActive(), "Spinner stopped during saving");
        window.close();
        until([&]{return !window.isVisible() && !exit.isEmpty();}, "Close during save failed");
        require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
        // Simulation full-platen dimensions at 600 dpi, not a physical measurement.
        require(QImageReader(file(1)).size() == QSize(5100, 7020), "Close during save lost or truncated page");
        require(QDir(output).entryList(QDir::Files).size()==1, "Temporary file left after close");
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
            require(window.isVisible() && color->isEnabled() && exit.isEmpty(), "Temporary power loss closed the session");
            color->click();
            until([&]{return next()==2 && color->isEnabled();}, "Power-on recovery failed");
        } else {
            window.close();
            message->accept();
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
    } else if(app.arguments().contains("--buttons")) {
        until([&]{return QFile::exists(file(1)) && QFile::exists(file(2)) && next()==4;},"Scripted scans not completed");
        // File removal can become visible before the queued GUI completion
        // signal is handled. Wait for both the filesystem and the ready UI.
        until([&]{return next()==3 && !QFile::exists(file(3)) && color->isEnabled();},
              "Scripted Delete did not complete or restore scan controls");
        require(!remove->isEnabled(),"Unexpected controls after deletion");
        std::cout<<"GUI physical-button workflow passed\n";
    } else {
        require(next()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Unexpected automatic scan");
        require(colorDpi->currentText()=="300" && widget<QComboBox>(window,"dpi1")->currentText()=="300","Default resolutions");
        // Preferences are transactional and never start an acquisition.
        auto editPreferences=[&](bool accept,int digits,int quality,int threshold){
            QTimer::singleShot(0,&window,[&window,accept,digits,quality,threshold]{
                auto* dialog=window.findChild<QDialog*>();
                if(!dialog) return;
                dialog->findChild<QSpinBox*>("preferenceDigits")->setValue(digits);
                dialog->findChild<QSpinBox*>("preferenceQuality")->setValue(quality);
                dialog->findChild<QSpinBox*>("preferenceThreshold")->setValue(threshold);
                if(accept) dialog->accept(); else dialog->reject();
            });
            preferences->click();
        };
        editPreferences(false,5,70,100);
        require(QSettings().value("digits").toInt()==4 && QSettings().value("quality").toInt()==95,"Cancelled preferences changed settings");
        editPreferences(true,5,80,110);
        require(QSettings().value("digits").toInt()==5 && QSettings().value("quality").toInt()==80 && QSettings().value("threshold").toInt()==110,"Preferences not committed");
        editPreferences(true,4,95,128);
        require(QDir(output).entryList(QDir::Files).isEmpty() && next()==1,"Preferences triggered acquisition");
        preview->click(); require(spinnerActive(),"Preview progress not shown"); requireZoomEnabled(false); until([&]{return color->isEnabled();},"Preview failed");
        require(QDir(output).entryList(QDir::Files).isEmpty() && next()==1 && cropView->isChecked() && !pageView->isEnabled(),"Preview consumed a page or view state incorrect");
        requireZoomEnabled(true);
        color->click(); until([&]{return next()==2 && color->isEnabled();},"Color scan not saved");
        require(spinnerIdle() && info->text().contains("scan_0001.png") && info->text().contains("300 dpi"),"Missing saved image metadata or stale progress");
        // 30 x 40 mm at 300 dpi, truncated to 354 x 472 simulated pixels.
        QImage first(file(1)); require(first.size()==QSize(354,472),"Saved scan did not use the persisted crop");
        require(qRound(first.dotsPerMeterX()*0.0254)==300,"DPI metadata");
        require(pageView->isChecked() && cropView->isEnabled(),"Saved page did not select page view");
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
        cropView->click(); require(!rotateRight->isEnabled() && cropView->isChecked() && color->isEnabled() && next()==2,"Cached preview triggered a scan");
        pageView->click(); require(pageView->isChecked() && color->isEnabled() && next()==2,"Cached page triggered a scan");
        cropView->click();
        auto* view=widget<book::ImageView>(window,"imageView");
        // The four actual toolbar buttons must operate on the cached preview.
        const auto fitImage = view->grab().toImage();
        toolbarButton(window,"zoomIn")->click();
        require(view->grab().toImage()!=fitImage,"Zoom in did not change preview");
        const auto enlarged = view->grab().toImage();
        toolbarButton(window,"zoomOut")->click();
        require(view->grab().toImage()!=enlarged,"Zoom out did not change preview");
        toolbarButton(window,"zoomActual")->click();
        require(view->grab().toImage()!=fitImage,"100% did not change preview");
        toolbarButton(window,"zoomFit")->click();
        require(view->grab().toImage()==fitImage && next()==2,"Fit did not restore preview or changed numbering");
        // Resize the right edge of the single rectangle by a known screen displacement.
        std::cout<<"Portrait viewport: "<<view->width()<<" x "<<view->height()<<"; window: "<<window.width()<<" x "<<window.height()<<"\n";
        // The simulation preview is 850 x 1170 pixels for the nominal
        // 215.9 x 297.18 mm platen at 100 dpi; map the persisted crop edge.
        const double scale=std::min(double(view->width()-8)/850,double(view->height()-8)/1170);
        const QPointF offset((view->width()-850*scale)/2,(view->height()-1170*scale)/2);
        const QPoint edge(qRound(offset.x()+31*850*scale/215.9),qRound(offset.y()+22*1170*scale/297.18));
        QTest::mousePress(view,Qt::LeftButton,Qt::NoModifier,edge);
        QTest::mouseMove(view,edge+QPoint(20,0));
        QTest::qWait(20);
        require(QSettings().value("crop").toRectF().width()==30,"Crop persisted before mouse release");
        QTest::mouseRelease(view,Qt::LeftButton,Qt::NoModifier,edge+QPoint(20,0));
        const auto edited=QSettings().value("crop").toRectF();
        require(edited.width()>30 && edited.height()==40,"Crop resize was not persisted");
        gray->click(); until([&]{return next()==3 && color->isEnabled();},"Gray scan not saved");
        require(QImage(file(2)).width()>first.width(),"Edited crop was not used by scan");
        bw->click(); until([&]{return next()==4 && color->isEnabled();},"B&W scan not saved");
        QImage mono(file(3)); require(!mono.isNull() && mono.depth()==1,"B&W format not packed");
        remove->click(); until([&]{return next()==3 && color->isEnabled();},"Delete did not roll back number");
        require(!QFile::exists(file(3)) && !remove->isEnabled() && !pageView->isEnabled(),"Deleted page still present or repeated deletion enabled");
        // An undisplayed cached preview must not enable zoom in the empty page view.
        requireZoomEnabled(false);
        require(cropView->isEnabled(), "Deletion lost cached preview");
        cropView->click();
        requireZoomEnabled(true);
        bw->click(); until([&]{return next()==4 && color->isEnabled();},"Rescan failed");
        require(QImage(file(3))==mono,"Rescan did not preserve orientation");
        requireZoomEnabled(true);
        color->click(); cancel->click(); until([&]{return color->isEnabled();},"Cancel did not finish");
        require(next()==4 && !QFile::exists(file(4)),"Cancellation committed a page");
        // External additions must be discovered at the next scan, not only on settings changes.
        require(QFile::copy(file(1),file(8)),"External fixture file");
        color->click(); until([&]{return QFile::exists(file(9)) && color->isEnabled();},"External file not discovered");
        require(QImage(file(1))==first && QImage(file(8))==first && !QFile::exists(file(4)),"Existing file overwritten or stale counter used");
        remove->click(); until([&]{return !QFile::exists(file(9)) && color->isEnabled();},"Delete after external file failed");
        prefix->setText("book_"); require(next()==1 && !remove->isEnabled(),"New prefix did not reset numbering");
        require(colorDpi->isEditable() && colorDpi->findText("600")>=0,"Resolution presets missing");
        colorDpi->setEditText("325"); color->click();
        until([&]{return next()==2 && color->isEnabled();},"Custom resolution scan failed");
        const QImage custom(QDir(output).filePath("book_0001.png"));
        require(!custom.isNull() && qRound(custom.dotsPerMeterX()*0.0254)==325,"Custom resolution was not used");
        prefix->setText("scan_"); require(next()==9,"Returning to an existing prefix did not discover next number");
        colorDpi->setCurrentIndex(colorDpi->findText("300"));
        const auto failure=dir.filePath("failure"); require(QDir().mkpath(failure),"Failure fixture directory");
        folder->setText(failure); require(next()==1,"New folder did not reset numbering"); color->click();
        until([&]{return info->text().contains("scan_0001.png");}, "Output path not prepared");
        require(QDir().rmdir(failure),"Cannot remove fixture directory");
        until([&]{return window.findChild<QMessageBox*>("operationError")!=nullptr;},"Save failure did not show error dialog");
        require(spinnerIdle() && retry->isVisible(),"Save error did not retain page or hide progress");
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
        require(next()==1 && !remove->isEnabled() && !pageView->isEnabled(), "Delete did not clear last page");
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
        std::cout<<"GUI preview, scans, crop, deletion, retry, cancel and collision checks passed\n";
    }
    window.close(); until([&]{return !window.isVisible() && !exit.isEmpty();},"Scanner window did not close");
    require(exit.size()==1 && exit.at(0).at(0).toInt()==0, "Normal shutdown exit code");
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
