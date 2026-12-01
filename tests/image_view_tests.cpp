/**
 * @file
 * @brief Exercises fitted previews and bounded page navigation without SANE.
 */
#include "Appearance.h"
#include "ImageView.h"
#include <QApplication>
#include <QScrollBar>
#include <QStyleOptionSlider>
#include <QTest>
#include <QWheelEvent>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
QImage patternedImage(int width, int height) {
    // Distinct deterministic pixel values reveal unintended shifts or blank edges.
    QImage image(width,height,QImage::Format_RGB32);
    for (int y=0; y<height; ++y) {
        auto* line=reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x=0; x<width; ++x) line[x]=qRgb(x%251,y%251,123);
    }
    return image;
}
void drag(book::ImageView& view, QPoint delta) {
    const QPoint start=view.rect().center();
    QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,start);
    QTest::mouseMove(&view,start+delta);
    QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,start+delta);
}
void wheel(book::ImageView& view,int delta) {
    const QPoint center=view.rect().center();
    QWheelEvent event(center,view.mapToGlobal(center),QPoint(),QPoint(0,delta),
                      Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    QApplication::sendEvent(&view,&event);
}
}
int main(int argc,char** argv) try {
    QApplication app(argc,argv);
    book::applyDefaultAppearance(app);
    book::ImageView view;
    view.resize(500,400);
    view.show();
    app.processEvents();
    auto* horizontal=view.findChild<QScrollBar*>("horizontalImageScrollBar");
    auto* vertical=view.findChild<QScrollBar*>("verticalImageScrollBar");
    require(horizontal && vertical,"Missing scroll bars");
    auto visibility=[&](bool h,bool v) {
        require(horizontal->isVisible()==h && vertical->isVisible()==v,"Unexpected bar visibility");
    };
    const auto page=patternedImage(900,800);
    visibility(false,false);
    view.showImage(page,false,{},{});
    visibility(false,false);
    const auto fitted=view.grab().toImage();
    drag(view,{80,70});
    require(view.grab().toImage()==fitted,"Fitted page moved");
    view.actualSize();
    visibility(true,true);
    const QSize area(horizontal->width(),vertical->height());
    require(horizontal->maximum()==page.width()-area.width() && vertical->maximum()==page.height()-area.height(),"Incorrect 100% ranges");
    require(horizontal->pageStep()==area.width() && vertical->pageStep()==area.height(),"Incorrect page steps");
    horizontal->setValue(0); vertical->setValue(0);
    auto screenshot=view.grab().toImage();
    require(screenshot.pixel(0,0)==page.pixel(0,0) && screenshot.pixel(area.width()-1,area.height()-1)==page.pixel(area.width()-1,area.height()-1),"Top-left image mapping");
    horizontal->setValue(horizontal->maximum()); vertical->setValue(vertical->maximum());
    screenshot=view.grab().toImage();
    require(screenshot.pixel(area.width()-1,area.height()-1)==page.pixel(page.width()-1,page.height()-1),"Bottom-right image mapping");
    drag(view,{-100,-100});
    require(view.grab().toImage()==screenshot,"Pan exceeded far edge");
    horizontal->setValue(100); vertical->setValue(100);
    drag(view,{25,30});
    require(horizontal->value()==75 && vertical->value()==70,"Mouse pan did not update both bars");
    drag(view,{150,150});
    require(horizontal->value()==0 && vertical->value()==0,"Pan exceeded near edge");
    screenshot=view.grab().toImage();
    require(screenshot.pixel(0,0)==page.pixel(0,0),"Blank area at near edge");
    // Exercise real slider drags as well as programmatic positions.
    for (auto* bar : {horizontal,vertical}) {
        QStyleOptionSlider option;
        option.initFrom(bar);
        option.orientation=bar->orientation();
        option.minimum=bar->minimum(); option.maximum=bar->maximum();
        option.sliderPosition=bar->sliderPosition(); option.sliderValue=bar->value();
        option.singleStep=bar->singleStep(); option.pageStep=bar->pageStep();
        const QRect thumb=bar->style()->subControlRect(QStyle::CC_ScrollBar,&option,QStyle::SC_ScrollBarSlider,bar);
        require(!thumb.isEmpty(),"Missing scroll bar thumb");
        const QPoint target=thumb.center()+(bar==horizontal?QPoint(40,0):QPoint(0,40));
        QTest::mousePress(bar,Qt::LeftButton,Qt::NoModifier,thumb.center());
        QTest::mouseMove(bar,target);
        QTest::mouseRelease(bar,Qt::LeftButton,Qt::NoModifier,target);
        require(bar->value()>0 && view.grab().toImage().pixel(0,0)==page.pixel(horizontal->value(),vertical->value()),"Scroll bar drag did not move image");
    }
    wheel(view,120);
    require(horizontal->maximum()>page.width()-area.width(),"Wheel zoom did not update ranges");
    view.zoom(2);
    horizontal->setValue(horizontal->maximum()); vertical->setValue(vertical->maximum());
    const int oldMaximum=horizontal->maximum();
    view.resize(650,500);
    app.processEvents();
    require(horizontal->maximum()<oldMaximum && horizontal->value()<=horizontal->maximum() && vertical->value()<=vertical->maximum(),"Resize did not clamp ranges");
    const QRect cachedArea(0,0,horizontal->width(),vertical->height());
    const auto cached=view.grab().toImage().copy(cachedArea);
    const int hValue=horizontal->value(),vValue=vertical->value();
    view.setInteractionEnabled(false);
    require(!horizontal->isEnabled() && !vertical->isEnabled(),"Busy bars not disabled");
    view.showAcquisition(page);
    visibility(false,false);
    view.clearAcquisition();
    view.setInteractionEnabled(true);
    visibility(true,true);
    require(horizontal->value()==hValue && vertical->value()==vValue && view.grab().toImage().copy(cachedArea)==cached,"Transient acquisition lost cached navigation");
    view.zoom(0.1);
    visibility(false,false);
    view.fit();
    visibility(false,false);
    require(horizontal->maximum()==0 && vertical->maximum()==0,"Fit left stale scroll ranges");
    // Independent axes, including the case where one bar induces the other.
    view.resize(500,400); app.processEvents();
    view.showImage(patternedImage(800,200),false,{},{}); view.actualSize(); visibility(true,false);
    view.showImage(patternedImage(200,800),false,{},{}); view.actualSize(); visibility(false,true);
    view.showImage(patternedImage(500,800),false,{},{}); view.actualSize(); visibility(true,true);
    view.showImage(patternedImage(800,400),false,{},{}); view.actualSize(); visibility(true,true);
    view.resize(950,500); app.processEvents(); visibility(false,false);
    const QRectF bounds(0,0,215.9,297.2);
    view.showImage(page,true,bounds,bounds); visibility(false,false);
    const auto preview=view.grab().toImage();
    view.zoom(8); view.actualSize(); view.fit(); wheel(view,120);
    require(view.grab().toImage()==preview,"Preview navigation changed image");
    view.showImage({},false,{},{}); visibility(false,false);
    std::cout<<"Image view scroll bars, bounds, acquisition restoration and preview passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
