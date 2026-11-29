/** @file
 * @brief Exercises the real GUI workflow against the isolated simulation backend.
 */
#include "MainWindow.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <iostream>
#include <functional>
#include <stdexcept>

void require(bool condition,const char* message) { if(!condition) throw std::runtime_error(message); }
void until(const std::function<bool()>& predicate,const char* message,int timeout=15000) {
    QElapsedTimer timer; timer.start();
    while(!predicate() && timer.elapsed()<timeout) QTest::qWait(20);
    require(predicate(),message);
}
template<class T> T* widget(book::MainWindow& window,const char* name) {
    auto* child=window.findChild<T*>(name); require(child,"Missing test widget"); return child;
}
int main(int argc,char** argv) try {
    // A separate simulation state directory is mandatory. Never run this test on hardware.
    require(qEnvironmentVariableIsSet("OPTICBOOK4800_SIM_STATE_DIR"),"Simulation state directory required");
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("OpticBook4800Test"); QCoreApplication::setApplicationName("GuiSmoke");
    QTemporaryDir dir; require(dir.isValid(),"Temporary directory");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,dir.path());
    const auto output=dir.filePath("pages"); require(QDir().mkpath(output),"Output directory");
    {
        QSettings settings; settings.setValue("folder",output); settings.setValue("crop",QRectF(1,2,30,40)); settings.setValue("rotation",4); settings.setValue("next",99); settings.sync();
    }
    book::MainWindow window; window.show();
    auto* color=widget<QPushButton>(window,"scan0"); auto* gray=widget<QPushButton>(window,"scan1"); auto* bw=widget<QPushButton>(window,"scan2");
    auto* preview=widget<QPushButton>(window,"previewButton"); auto* remove=widget<QPushButton>(window,"deleteLast");
    auto* cancel=widget<QPushButton>(window,"cancelScan"); auto* retry=widget<QPushButton>(window,"retrySave");
    auto* next=widget<QSpinBox>(window,"nextNumber"); auto* folder=widget<QLineEdit>(window,"outputFolder");
    auto* prefix=widget<QLineEdit>(window,"outputPrefix");
    auto* cropView=widget<QPushButton>(window,"cropView"); auto* pageView=widget<QPushButton>(window,"pageView");
    auto* colorDpi=widget<QComboBox>(window,"dpi0");
    auto* rotateLeft=widget<QPushButton>(window,"rotate0");
    auto* rotateRight=widget<QPushButton>(window,"rotate1");
    auto* rotateHalf=widget<QPushButton>(window,"rotate2");
    auto* preferences=widget<QPushButton>(window,"preferences");
    auto file=[&](int n){return QDir(output).filePath(QString("scan_%1.png").arg(n,4,10,QChar('0')));};
    until([&]{return color->isEnabled();},"Scanner did not open");
    if(app.arguments().contains("--buttons")) {
        until([&]{return QFile::exists(file(1)) && QFile::exists(file(2)) && next->value()==4;},"Scripted scans not completed");
        until([&]{return next->value()==3 && !QFile::exists(file(3));},"Scripted Delete failed");
        require(color->isEnabled() && !remove->isEnabled(),"Unexpected controls after deletion");
        std::cout<<"GUI physical-button workflow passed\n";
    } else {
        require(next->value()==1 && QDir(output).entryList(QDir::Files).isEmpty(),"Unexpected automatic scan");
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
        require(QDir(output).entryList(QDir::Files).isEmpty() && next->value()==1,"Preferences triggered acquisition");
        preview->click(); until([&]{return color->isEnabled();},"Preview failed");
        require(QDir(output).entryList(QDir::Files).isEmpty() && next->value()==1 && cropView->isChecked() && !pageView->isEnabled(),"Preview consumed a page or view state incorrect");
        color->click(); until([&]{return next->value()==2 && color->isEnabled();},"Color scan not saved");
        QImage first(file(1)); require(first.size()==QSize(354,472),"Saved scan did not use the persisted crop");
        require(qRound(first.dotsPerMeterX()*0.0254)==300,"DPI metadata");
        require(pageView->isChecked() && cropView->isEnabled(),"Saved page did not select page view");
        require(rotateRight->isEnabled(),"Rotation not enabled after save");
        const auto originalWindowSize=window.size();
        rotateRight->click(); until([&]{return color->isEnabled();},"Manual rotation failed");
        require(QImage(file(1))==first.transformed(QTransform().rotate(90)),"Saved page not rotated right");
        require(next->value()==2 && window.size()==originalWindowSize,"Rotation changed numbering or window size");
        rotateHalf->click(); until([&]{return color->isEnabled();},"Half rotation failed");
        require(QImage(file(1))==first.transformed(QTransform().rotate(-90)),"Saved page not rotated 180 degrees");
        rotateRight->click(); until([&]{return color->isEnabled();},"Return rotation failed");
        require(QImage(file(1))==first,"Repeated rotation changed image pixels");
        rotateLeft->click(); until([&]{return color->isEnabled();},"Left rotation failed");
        rotateRight->click(); until([&]{return color->isEnabled();},"Inverse rotation failed");
        require(QImage(file(1))==first,"Inverse rotation changed image pixels");
        cropView->click(); require(!rotateRight->isEnabled() && cropView->isChecked() && color->isEnabled() && next->value()==2,"Cached preview triggered a scan");
        pageView->click(); require(pageView->isChecked() && color->isEnabled() && next->value()==2,"Cached page triggered a scan");
        cropView->click();
        auto* view=widget<book::ImageView>(window,"imageView");
        // Resize the right edge of the single rectangle by a known screen displacement.
        std::cout<<"Portrait viewport: "<<view->width()<<" x "<<view->height()<<"; window: "<<window.width()<<" x "<<window.height()<<"\n";
        const double scale=std::min(double(view->width()-8)/850,double(view->height()-8)/1170);
        const QPointF offset((view->width()-850*scale)/2,(view->height()-1170*scale)/2);
        const QPoint edge(qRound(offset.x()+31*850*scale/215.9),qRound(offset.y()+22*1170*scale/297.18));
        QTest::mousePress(view,Qt::LeftButton,Qt::NoModifier,edge);
        QTest::mouseMove(view,edge+QPoint(20,0));
        QTest::mouseRelease(view,Qt::LeftButton,Qt::NoModifier,edge+QPoint(20,0));
        const auto edited=QSettings().value("crop").toRectF();
        require(edited.width()>30 && edited.height()==40,"Crop resize was not persisted");
        gray->click(); until([&]{return next->value()==3 && color->isEnabled();},"Gray scan not saved");
        require(QImage(file(2)).width()>first.width(),"Edited crop was not used by scan");
        bw->click(); until([&]{return next->value()==4 && color->isEnabled();},"B&W scan not saved");
        QImage mono(file(3)); require(!mono.isNull() && mono.depth()==1,"B&W format not packed");
        remove->click(); until([&]{return next->value()==3 && color->isEnabled();},"Delete did not roll back number");
        require(!QFile::exists(file(3)) && !remove->isEnabled() && !pageView->isEnabled(),"Deleted page still present or repeated deletion enabled");
        bw->click(); until([&]{return next->value()==4 && color->isEnabled();},"Rescan failed");
        require(QImage(file(3))==mono,"Rescan did not preserve orientation");
        color->click(); cancel->click(); until([&]{return color->isEnabled();},"Cancel did not finish");
        require(next->value()==4 && !QFile::exists(file(4)),"Cancellation committed a page");
        next->setValue(1); color->click(); QTest::qWait(300);
        require(next->value()==1 && QImage(file(1))==first,"Existing file overwritten");
        prefix->setText("book_"); require(next->value()==1 && !remove->isEnabled(),"New prefix did not reset numbering");
        require(colorDpi->isEditable() && colorDpi->findText("600")>=0,"Resolution presets missing");
        colorDpi->setEditText("325"); color->click();
        until([&]{return next->value()==2 && color->isEnabled();},"Custom resolution scan failed");
        const QImage custom(QDir(output).filePath("book_0001.png"));
        require(!custom.isNull() && qRound(custom.dotsPerMeterX()*0.0254)==325,"Custom resolution was not used");
        prefix->setText("scan_"); require(next->value()==4,"Returning to an existing prefix did not discover next number");
        colorDpi->setCurrentIndex(colorDpi->findText("300"));
        const auto failure=dir.filePath("failure"); require(QDir().mkpath(failure),"Failure fixture directory");
        folder->setText(failure); require(next->value()==1,"New folder did not reset numbering"); color->click(); require(QDir().rmdir(failure),"Cannot remove fixture directory");
        until([&]{return retry->isVisible();},"Save error did not retain page");
        require(next->value()==1 && !color->isEnabled(),"Save error advanced number or enabled scan");
        require(QDir().mkpath(failure),"Cannot repair failure fixture"); retry->click();
        until([&]{return next->value()==2 && color->isEnabled();},"Retry did not save pending image");
        require(QFile::exists(QDir(failure).filePath("scan_0001.png")),"Retry file missing");
        std::cout<<"GUI preview, scans, crop, deletion, retry, cancel and collision checks passed\n";
    }
    window.close(); until([&]{return !window.isVisible();},"Scanner window did not close");
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
