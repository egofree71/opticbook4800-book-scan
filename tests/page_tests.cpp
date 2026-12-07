// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file
 * @brief Offline image and file-policy tests using synthetic frames and temporary files.
 */
#include "Page.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <atomic>
#include <thread>
#include <iostream>
#include <stdexcept>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
using namespace book;
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
template<class Operation>
std::string failure(Operation operation) {
    try { operation(); } catch(const std::exception& e) { return e.what(); }
    throw std::runtime_error("Expected operation to fail");
}
namespace {
int syncFailure = 0;
bool failDirectorySync = false;
}
extern "C" int __real_fsync(int);
extern "C" int __wrap_fsync(int fd) {
    struct stat info{};
    if (syncFailure && ::fstat(fd, &info) == 0 && bool(S_ISDIR(info.st_mode)) == failDirectorySync) {
        errno = syncFailure;
        return -1;
    }
    return __real_fsync(fd);
}
int main(int argc,char** argv) try {
    // Deterministic synthetic permission fixture: 0666 & ~0022 = 0644.
    ::umask(0022);
    book::initializePagePermissions();
    QCoreApplication app(argc,argv);
    // Synthetic odd-sized, asymmetric frames exercise packed bits, row
    // padding, middle-row handling and orientation parity in every mode.
    for(auto mode:{Mode::Color,Mode::Gray,Mode::Binary}) {
        const int stride=mode==Mode::Color?16:mode==Mode::Gray?8:4;
        Frame frame{5,3,stride,300,mode,std::vector<unsigned char>(stride*3,0)};
        auto image=toImage(std::move(frame));
        if(mode==Mode::Binary) image.setPixel(0,0,1);
        else image.setPixelColor(0,0,Qt::white);
        const auto first=image.pixel(0,0),last=image.pixel(4,2);
        require(first!=last,"Fixture is not asymmetric");
        rotateImage(image,rotationDegrees(Rotation::Odd,2)); require(image.pixel(0,0)==first,"Even page rotated");
        rotateImage(image,rotationDegrees(Rotation::Odd,3)); require(image.pixel(4,2)==first && image.pixel(0,0)==last,"Incorrect 180 degree rotation");
        rotateImage(image,rotationDegrees(Rotation::Even,4)); require(image.pixel(0,0)==first,"Even page not rotated");
        rotateImage(image,rotationDegrees(Rotation::Right,1)); require(image.size()==QSize(3,5),"90 degree dimensions");
        require(image.pixel(2,0)==first,"90 degree orientation");
        require(qRound(image.dotsPerMeterX()*0.0254)==300,"DPI metadata lost");
        const auto landscape=image.copy();
        rotateImage(image,rotationDegrees(Rotation::Odd,1));
        require(image==landscape.transformed(QTransform().rotate(180)),"180 degree rotation after landscape rotation");
        rotateImage(image,rotationDegrees(Rotation::Odd,1));
        rotateImage(image,rotationDegrees(Rotation::Left,1));
        require(image.size()==QSize(5,3) && image.pixel(0,0)==first,"90 degree inverse");
    }
    QTemporaryDir dir; require(dir.isValid(),"Temporary directory");
    require(discoverNextNumber(dir.path(),"book_","png")==1,"Empty folder number discovery");
    // Synthetic names exercise holes, format isolation, equivalent extensions,
    // mixed widths, exact prefixes and rejection of non-image/partial names.
    for(const auto* name:{"scan_0001.png","book_1.png","book_0002.png","book_4.PNG",
                          "book_0001.JPG","book_2.JpEg","book_0004.jpg",
                          "book_1.tiff","book_0003.TIF","book_3.pdf","book_3.png.partial",
                          "book_3x.png","book_other_3.png","only_3.jpg","book_0.png",
                          "book_00000000000000000002.PNG"}) {
        QFile fixture(dir.filePath(name)); require(fixture.open(QIODevice::WriteOnly),"Number discovery fixture");
    }
    require(discoverNextNumber(dir.path(),"book_","png")==3,"PNG gap across widths and case");
    require(discoverNextNumber(dir.path(),"book_","jpg")==3,"JPEG aliases and case");
    require(discoverNextNumber(dir.path(),"book_","tif")==2,"TIFF aliases and case");
    require(discoverNextNumber(dir.path(),"scan_","png")==2,"Independent prefix numbering");
    require(discoverNextNumber(dir.path(),"new_","png")==1,"New prefix must start at one");
    require(discoverNextNumber(dir.path(),"only_","png")==1,"New format must start at one");
    require(discoverNextNumber(dir.filePath("missing"),"book_","png")==1,"Missing folder must start at one");
    { QFile oversized(dir.filePath("limit_999999999999999999999.png")); require(oversized.open(QIODevice::WriteOnly),"Oversized fixture"); }
    { QFile nearLimit(dir.filePath("limit_999999997.png")); require(nearLimit.open(QIODevice::WriteOnly),"Near-limit fixture"); }
    require(discoverNextNumber(dir.path(),"limit_","png")==1,"Large suffixes must not hide lower gaps");
    require(discoverNextNumber(dir.path(),"limit_","jpg")==1,"Large suffixes must not affect other formats");
    require(QDir().mkdir(dir.filePath("blocked_0001.png")),"Directory fixture");
    require(::symlink("missing-target",QFile::encodeName(dir.filePath("blocked_0002.png")).constData())==0,"Dangling symlink fixture");
    require(discoverNextNumber(dir.path(),"blocked_","png")==3,"Occupied non-file names must be skipped");
    bool invalidFormat=false;
    try { discoverNextNumber(dir.path(),"book_","bmp"); } catch(const std::invalid_argument&) { invalidFormat=true; }
    require(invalidFormat,"Unsupported format accepted");
    // The prepared destination also determines alternating rotation.
    OutputSettings output{dir.path(),"book_","png",true};
    const auto png=preparePage(output);
    output.format="jpg";
    const auto jpeg=preparePage(output);
    output.format="tif";
    const auto tiff=preparePage(output);
    require(png.number==3 && png.path.endsWith("book_0003.png") &&
            jpeg.number==3 && jpeg.path.endsWith("book_0003.jpg") &&
            tiff.number==2 && tiff.path.endsWith("book_0002.tif"),"Prepared format-specific destination");
    require(rotationDegrees(Rotation::Odd,png.number)==180 && rotationDegrees(Rotation::Odd,tiff.number)==0,
            "Rotation must follow allocated gap number");
    QImage gapImage(12,9,QImage::Format_RGB888); gapImage.fill(Qt::red);
    savePage(gapImage,png.path,"png",95);
    output.format="png";
    require(preparePage(output).number==5,"Filled gap must advance past existing pages");
    require(QFile::remove(dir.filePath("book_1.png")) && QFile::remove(dir.filePath("book_4.PNG")),"External deletion fixtures");
    require(preparePage(output).number==1,"Lowest of multiple gaps must be reused first");
    savePage(gapImage,preparePage(output).path,"png",95);
    require(preparePage(output).number==4,"Second gap must be reused next");
    removePage(dir.filePath("book_2.JpEg"));
    output.format="jpg";
    require(preparePage(output).number==2 && discoverNextNumber(dir.path(),"book_","png")==4,
            "Deletion must affect only the corresponding format");
    const auto path=pagePath(dir.path(),"scan_",43,"png"); require(path.endsWith("scan_0043.png"),"Filename");
    QImage image(12,9,QImage::Format_RGB888); image.fill(Qt::red); image.setDotsPerMeterX(11811); image.setDotsPerMeterY(11811);
    savePage(image,path,"png",95); QImage loaded(path); require(!loaded.isNull() && loaded.pixelColor(0,0)==Qt::red,"Saved image incorrect");
    struct stat mode{};
    require(::stat(QFile::encodeName(path).constData(), &mode) == 0 && (mode.st_mode & 0777) == 0644,
            "New file did not respect umask");
    require(::chmod(QFile::encodeName(path).constData(), 0640) == 0, "Change fixture permissions");
    image.fill(Qt::blue); bool rejected=false; try {savePage(image,path,"png",95);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(path).pixelColor(0,0)==Qt::red,"Existing file overwritten");
    replacePage(image,path,"png",95);
    require(QImage(path).pixelColor(0,0)==Qt::blue,"Manual replacement failed");
    require(::stat(QFile::encodeName(path).constData(), &mode) == 0 && (mode.st_mode & 0777) == 0640,
            "Replacement changed permissions");
    rejected=false; try {replacePage(image,path,"invalid",95);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(path).pixelColor(0,0)==Qt::blue,"Failed replacement damaged file");
    // Deliberate external replacement: the dedicated-directory policy
    // authorizes the eligible path, not the on-disk pixel identity.
    require(QFile::remove(path),"Remove replacement fixture");
    image.fill(Qt::green); savePage(image,path,"png",95);
    replacePage(loaded,path,"png",95);
    require(QImage(path).pixelColor(0,0)==Qt::red,"Rotation replacement did not use cached pixels");
    require(QFile::remove(path),"Remove external deletion fixture");
    savePage(image,path,"png",95);
    require(image.save(path,"PNG"),"Modify deletion fixture in place");
    removePage(path);
    require(!QFile::exists(path),"Eligible changed page not deleted");
    rejected=false; try {replacePage(image,path,"png",95);} catch(const std::exception&) {rejected=true;}
    require(rejected && !QFile::exists(path),"Missing page was recreated");
    removePage(path);
    require(!QFile::exists(path),"Missing page deletion did not remain absent");
    require(QDir().mkpath(path),"Create non-file target fixture");
    rejected=false; try {replacePage(image,path,"png",95);} catch(const std::exception&) {rejected=true;}
    require(rejected && QFileInfo(path).isDir(),"Non-file target replaced");
    rejected=false; try {removePage(path);} catch(const std::exception&) {rejected=true;}
    require(rejected && QFileInfo(path).isDir(),"Non-file target deleted");
    require(QDir().rmdir(path),"Clean non-file fixture");
    require(::symlink("missing.png", QFile::encodeName(path).constData())==0, "Dangling symlink fixture");
    failure([&]{removePage(path);});
    failure([&]{replacePage(image,path,"png",95);});
    require(QFileInfo(path).isSymLink(), "Dangling symlink was removed or replaced");
    require(QFile::remove(path), "Remove symlink fixture");
    rejected=false; try {pagePath(dir.path(),"../bad",1,"png");} catch(const std::exception&) {rejected=true;} require(rejected,"Unsafe prefix accepted");
    rejected=false; try {savePage(image,dir.path()+"/missing/test.png","png",95);} catch(const std::exception&) {rejected=true;} require(rejected,"Missing directory accepted");
    // Two writers contend for an unreserved name; no-replace publication
    // must commit exactly one complete image.
    const auto race=dir.filePath("race.png");
    std::atomic<int> successes{0};
    auto writeRace=[&]{try {savePage(image,race,"png",95); ++successes;} catch(const std::exception&) {}};
    std::thread a(writeRace),b(writeRace); a.join(); b.join();
    require(successes==1 && !QImage(race).isNull(),"Concurrent publication must have exactly one winner");
    // A legal final name must not lose usable bytes to the temporary suffix.
    const long nameMax=::pathconf(QFile::encodeName(dir.path()).constData(),_PC_NAME_MAX);
    if(nameMax>=250 && nameMax<4096) {
        const OutputSettings longName{dir.path(),QString(int(nameMax)-8,'p'),"png",true};
        const auto destination=preparePage(longName);
        savePage(image,destination.path,"png",95);
        replacePage(gapImage,destination.path,"png",95);
        require(QImage(destination.path).pixelColor(0,0)==gapImage.pixelColor(0,0),"Maximum-length filename failed");
        auto tooLong=longName;
        tooLong.prefix+='p';
        require(failure([&]{preparePage(tooLong);}).find(std::strerror(ENAMETOOLONG))!=std::string::npos,
                "Overlong destination was not diagnosed before acquisition");
        removePage(destination.path);
    }
    if(::geteuid()!=0) {
        QTemporaryDir restricted;
        require(restricted.isValid(),"Restricted directory fixture");
        const auto restrictedPath=QFile::encodeName(restricted.path());
        const auto target=restricted.filePath("page.png");
        savePage(image,target,"png",95);
        require(::chmod(restrictedPath.constData(),0555)==0,"Read-only directory fixture");
        const auto denied=failure([&]{preparePage({restricted.path(),"scan_","png",true});});
        failure([&]{removePage(target);});
        require(::chmod(restrictedPath.constData(),0000)==0,"Inaccessible directory fixture");
        failure([&]{removePage(target);});
        require(::chmod(restrictedPath.constData(),0700)==0,"Restore directory access");
        require(denied.find(std::strerror(EACCES))!=std::string::npos && QFile::exists(target),
                "Access failure was not diagnosed or page removed");
    }
    // Real write failure, independent of free disk space. A bounded file
    // size forces the encoder's writes to fail without altering the filesystem.
    struct rlimit originalLimit{};
    require(::getrlimit(RLIMIT_FSIZE,&originalLimit)==0,"Read file-size limit");
    if(originalLimit.rlim_cur>4096) {
        const auto previousHandler=std::signal(SIGXFSZ,SIG_IGN);
        auto limit=originalLimit;
        limit.rlim_cur=4096;
        require(::setrlimit(RLIMIT_FSIZE,&limit)==0,"Limit file size");
        QImage noisy(200,200,QImage::Format_RGB888);
        unsigned value=17;
        for(int y=0;y<noisy.height();++y)
            for(int x=0;x<noisy.width()*3;++x) {
                value=value*1664525u+1013904223u;
                noisy.scanLine(y)[x]=value>>24;
            }
        const auto writeTarget=dir.filePath("write-failure.png");
        std::string writeError;
        try { savePage(noisy,writeTarget,"png",95); }
        catch(const std::exception& e) { writeError=e.what(); }
        require(::setrlimit(RLIMIT_FSIZE,&originalLimit)==0,"Restore file-size limit");
        std::signal(SIGXFSZ,previousHandler);
        require(writeError.find("Cannot write temporary image")!=std::string::npos &&
                !QFile::exists(writeTarget) && QDir(dir.path()).entryList({".opticbook-*"},QDir::Files|QDir::Hidden).isEmpty(),
                "Write failure not reported precisely or left a partial image");
        savePage(noisy,writeTarget,"png",95);
        require(QImage(writeTarget).convertToFormat(noisy.format())==noisy,"Retry after write failure lost pixels");
    }
    const auto syncTarget=dir.filePath("sync.png");
    syncFailure=EIO;
    const auto syncError=failure([&]{savePage(image,syncTarget,"png",95);});
    syncFailure=0;
    require(syncError.find("Cannot synchronize image to disk")!=std::string::npos &&
            syncError.find(std::strerror(EIO))!=std::string::npos && !QFile::exists(syncTarget),
            "Image synchronization failure published a page or hid the cause");
    syncFailure=EIO;
    failDirectorySync=true;
    const bool synced=savePage(image,syncTarget,"png",95);
    syncFailure=0;
    failDirectorySync=false;
    require(!synced && !QImage(syncTarget).isNull(),"Post-publication directory sync failure was not a warning");
    // Literal naming neither allocates a number nor applies alternating rotation.
    OutputSettings literal{dir.path(),"W1a","png",false};
    const auto named=preparePage(literal);
    require(named.number==0 && named.path==dir.filePath("W1a.png"),"Literal output name");
    require(rotationDegrees(Rotation::Even,0)==0 && rotationDegrees(Rotation::Odd,0)==0 &&
            rotationDegrees(Rotation::Right,0)==90,"Literal rotation policy");
    require(pagePath(dir.path(),"book_",10000,"png").endsWith("book_10000.png"),"Number width must grow");
    savePage(gapImage,named.path,"png",95);
    rejected=false; try {preparePage(literal);} catch(const std::exception&) {rejected=true;}
    require(rejected && QImage(named.path).pixelColor(0,0)==Qt::red,"Unapproved overwrite accepted");
    literal.overwrite=true;
    require(preparePage(literal).path==named.path,"Approved replacement not prepared");
    gapImage.fill(Qt::green);
    replacePage(gapImage,named.path,"png",95);
    require(QImage(named.path).pixelColor(0,0)==Qt::green,"Approved replacement failed");
    literal.prefix="";
    rejected=false; try {preparePage(literal);} catch(const std::exception&) {rejected=true;}
    require(rejected,"Empty literal name accepted");
    literal.prefix="blocked";
    require(QDir().mkdir(dir.filePath("blocked.png")),"Literal directory fixture");
    rejected=false; try {preparePage(literal);} catch(const std::exception&) {rejected=true;}
    require(rejected,"Directory accepted for replacement");
    literal.prefix="link";
    require(::symlink("W1a.png",QFile::encodeName(dir.filePath("link.png")).constData())==0,"Literal symlink fixture");
    rejected=false; try {preparePage(literal);} catch(const std::exception&) {rejected=true;}
    require(rejected,"Symlink accepted for replacement");
    const auto formats=QImageWriter::supportedImageFormats();
    for(const auto& format:{QString("jpg"),QString("tif")}) {
        if(!formats.contains(format.toLatin1()) && !(format=="tif" && formats.contains("tiff"))) continue;
        const auto target=dir.filePath("format."+format);
        savePage(image,target,format,95);
        require(QImage(target).size()==image.size(),"Optional image format round trip");
        std::cout<<"Format "<<format.toStdString()<<" passed\n";
    }
    if (formats.contains("tif") || formats.contains("tiff")) {
        // Synthetic uniform pixels make lossless compression observable;
        // this size ratio is not a benchmark for real book images.
        QImage uniform(512, 512, QImage::Format_RGB888);
        uniform.fill(Qt::white);
        const auto target = dir.filePath("compressed.tif");
        savePage(uniform, target, "tif", 95);
        require(QFileInfo(target).size() < uniform.sizeInBytes() / 4, "TIFF compression inactive");
        require(QImage(target).pixelColor(0,0) == Qt::white, "Compressed TIFF pixels");
        const auto plain=dir.filePath("uncompressed.tif");
        savePage(uniform,plain,"tif",95,0);
        require(QFileInfo(plain).size()>=uniform.sizeInBytes(),"Uncompressed TIFF size");
        require(QImage(plain).convertToFormat(uniform.format())==uniform,"Uncompressed TIFF pixels");
        replacePage(uniform,plain,"tif",95,1);
        require(QFileInfo(plain).size()<uniform.sizeInBytes()/4,"TIFF replacement compression");
    }
    // Lossless restoration preserves grayscale samples, packed monochrome
    // pixels, dimensions and resolution; JPEG decodes monochrome as grayscale.
    for (const auto mode : {Mode::Gray, Mode::Binary}) {
        const int stride = mode==Mode::Gray ? 16 : 4;
        auto source = toImage(Frame{13,7,stride,300,mode,std::vector<unsigned char>(stride*7,0)});
        if (mode==Mode::Gray) source.setPixelColor(2,3,QColor(127,127,127));
        else source.setPixel(2,3,1);
        for (const auto& format : {QString("png"),QString("tif"),QString("jpg")}) {
            if (format=="tif" && !formats.contains("tif") && !formats.contains("tiff")) continue;
            if (format=="jpg" && !formats.contains("jpg") && !formats.contains("jpeg")) continue;
            const auto target=dir.filePath(QString("resume-%1.%2").arg(int(mode)).arg(format));
            savePage(source,target,format,95);
            const auto decoded=loadSavedPage(target,format);
            require(decoded.size()==source.size() && qRound(decoded.dotsPerMeterX()*0.0254)==300 &&
                    qRound(decoded.dotsPerMeterY()*0.0254)==300,"Restored gray/mono dimensions or DPI");
            if (format=="jpg") {
                require(decoded.format()==QImage::Format_Grayscale8,"JPEG gray/mono decode format");
            } else {
                require(decoded.format()==source.format(),"Lossless gray/mono decode format");
                for (int y=0;y<source.height();++y)
                    for (int x=0;x<source.width();++x)
                        require(decoded.pixel(x,y)==source.pixel(x,y),"Lossless gray/mono pixel mismatch");
            }
        }
    }
    // Resume accepts an externally retouched image at the recorded path.
    const auto resumePath=dir.filePath("resume.png");
    QImage resumeImage(21,17,QImage::Format_RGB888); resumeImage.fill(Qt::red);
    savePage(resumeImage,resumePath,"png",95);
    require(loadSavedPage(resumePath,"png").pixelColor(0,0)==QColor(Qt::red),"Resume decode");
    resumeImage.fill(Qt::blue);
    rotateImage(resumeImage,90);
    replacePage(resumeImage,resumePath,"png",95);
    require(loadSavedPage(resumePath,"png").pixelColor(0,0)==QColor(Qt::blue),"Retouched page not restored");
    const auto symlinkPath=dir.filePath("resume-link.png");
    require(QFile::link(resumePath,symlinkPath),"Resume symlink fixture");
    require(loadSavedPage(symlinkPath,"png").isNull(),"Symlink accepted for resume");
    failure([&]{removePage(symlinkPath);});
    failure([&]{replacePage(resumeImage,symlinkPath,"png",95);});
    require(loadSavedPage(resumePath,"png").pixelColor(0,0)==QColor(Qt::blue),"Symlink operation changed page");
    removePage(resumePath);
    require(!QFile::exists(resumePath) && loadSavedPage(resumePath,"png").isNull(),"Missing page restored");
    removePage(resumePath);
    std::cout<<"Page tests passed\n";
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
