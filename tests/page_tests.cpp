#include "Page.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QImageReader>
#include <QImageWriter>
#include <atomic>
#include <thread>
#include <iostream>
#include <stdexcept>
using namespace book;
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
int main(int argc,char** argv) try {
    QCoreApplication app(argc,argv);
    for(auto mode:{Mode::Color,Mode::Gray,Mode::Binary}) {
        const int stride=mode==Mode::Color?16:mode==Mode::Gray?8:4;
        Frame frame{5,3,stride,300,mode,std::vector<unsigned char>(stride*3,0)};
        auto image=toImage(std::move(frame));
        if(mode==Mode::Binary) image.setPixel(0,0,1);
        else image.setPixelColor(0,0,Qt::white);
        const auto first=image.pixel(0,0),last=image.pixel(4,2);
        require(first!=last,"Fixture is not asymmetric");
        rotatePage(image,Rotation::Odd,2); require(image.pixel(0,0)==first,"Even page rotated");
        rotatePage(image,Rotation::Odd,3); require(image.pixel(4,2)==first && image.pixel(0,0)==last,"Incorrect 180 degree rotation");
        rotatePage(image,Rotation::Even,4); require(image.pixel(0,0)==first,"Even page not rotated");
        rotatePage(image,Rotation::Right,1); require(image.size()==QSize(3,5),"90 degree dimensions");
        require(image.pixel(2,0)==first,"90 degree orientation");
        require(qRound(image.dotsPerMeterX()*0.0254)==300,"DPI metadata lost");
        const auto landscape=image.copy();
        rotatePage(image,Rotation::Odd,1);
        require(image==landscape.transformed(QTransform().rotate(180)),"180 degree rotation after landscape rotation");
        rotatePage(image,Rotation::Odd,1);
        rotatePage(image,Rotation::Left,1);
        require(image.size()==QSize(5,3) && image.pixel(0,0)==first,"90 degree inverse");
    }
    PageSequence sequence;
    sequence.reset(43);
    require(sequence.next()==43 && sequence.lastPath().isEmpty(),"Initial sequence");
    sequence.saved("scan_0043.png",43);
    require(sequence.next()==44 && sequence.lastPath()=="scan_0043.png","Save commit");
    sequence.deleted(); require(sequence.next()==43 && sequence.lastPath().isEmpty(),"Deletion rollback");
    sequence.deleted(); require(sequence.next()==43,"Repeated deletion changed number");
    sequence.saved("scan_0043.png",43); sequence.reset(100);
    require(sequence.next()==100 && sequence.lastPath().isEmpty(),"Output sequence change");
    QTemporaryDir dir; require(dir.isValid(),"Temporary directory");
    require(discoverNextNumber(dir.path(),"book_")==1,"Empty folder number discovery");
    for(const auto* name:{"scan_0001.png","book_0002.png","book_0005.JPG","book_12.tiff",
                          "book_999.pdf","book_999.png.partial","book_99x.png","book_other_99.png"}) {
        QFile fixture(dir.filePath(name)); require(fixture.open(QIODevice::WriteOnly),"Number discovery fixture");
    }
    require(discoverNextNumber(dir.path(),"book_")==13,"Highest matching image number across formats and widths");
    require(discoverNextNumber(dir.path(),"scan_")==2,"Independent prefix numbering");
    require(discoverNextNumber(dir.path(),"new_")==1,"New prefix must start at one");
    require(discoverNextNumber(dir.filePath("missing"),"book_")==1,"Missing folder must start at one");
    { QFile oversized(dir.filePath("limit_999999999999999999999.png")); require(oversized.open(QIODevice::WriteOnly),"Oversized fixture"); }
    require(discoverNextNumber(dir.path(),"limit_")==999999998,"Number exhaustion must not overflow");
    const auto path=pagePath(dir.path(),"scan_",4,43,"png"); require(path.endsWith("scan_0043.png"),"Filename");
    QImage image(12,9,QImage::Format_RGB888); image.fill(Qt::red); image.setDotsPerMeterX(11811); image.setDotsPerMeterY(11811);
    auto identity=savePage(image,path,"png",95); QImage loaded(path); require(!loaded.isNull() && loaded.pixelColor(0,0)==Qt::red,"Saved image incorrect");
    image.fill(Qt::blue); bool rejected=false; try {savePage(image,path,"png",95);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(path).pixelColor(0,0)==Qt::red,"Existing file overwritten");
    identity=replacePage(image,path,"png",95,identity);
    require(QImage(path).pixelColor(0,0)==Qt::blue,"Manual replacement failed");
    rejected=false; try {replacePage(image,path,"invalid",95,identity);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(path).pixelColor(0,0)==Qt::blue,"Failed replacement damaged file");
    require(QFile::remove(path),"Remove replacement fixture");
    image.fill(Qt::green); savePage(image,path,"png",95);
    rejected=false; try {replacePage(loaded,path,"png",95,identity);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(path).pixelColor(0,0)==Qt::green,"Externally replaced file overwritten");
    rejected=false; try {pagePath(dir.path(),"../bad",4,1,"png");} catch(const std::exception&) {rejected=true;} require(rejected,"Unsafe prefix accepted");
    rejected=false; try {savePage(image,dir.path()+"/missing/test.png","png",95);} catch(const std::exception&) {rejected=true;} require(rejected,"Missing directory accepted");
    const auto race=dir.filePath("race.png");
    std::atomic<int> successes{0};
    auto writeRace=[&]{try {savePage(image,race,"png",95); ++successes;} catch(const std::exception&) {}};
    std::thread a(writeRace),b(writeRace); a.join(); b.join();
    require(successes==1 && !QImage(race).isNull(),"Concurrent publication must have exactly one winner");
    const auto formats=QImageWriter::supportedImageFormats();
    for(const auto& format:{QString("jpg"),QString("tif")}) {
        if(!formats.contains(format.toLatin1()) && !(format=="tif" && formats.contains("tiff"))) continue;
        const auto target=dir.filePath("format."+format);
        savePage(image,target,format,95);
        require(QImage(target).size()==image.size(),"Optional image format round trip");
        std::cout<<"Format "<<format.toStdString()<<" passed\n";
    }
    std::cout<<"Page tests passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
