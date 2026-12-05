// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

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
#include <cmath>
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
    // A physical half-inch limit must hold at different fitted scales,
    // for all four edges and both axes of a corner drag.
    const QImage platen=patternedImage(850,1170);
    QRectF edited;
    QObject::connect(&view,&book::ImageView::cropChanged,&view,[&](QRectF crop){edited=crop;});
    auto near=[](double a,double b){return std::abs(a-b)<1e-8;};
    for (const QSize size : {QSize(320,280),QSize(650,500)}) {
        view.resize(size); app.processEvents();
        const double scale=std::min(double(size.width()-8)/platen.width(),
                                    double(size.height()-8)/platen.height());
        const QPointF offset((size.width()-platen.width()*scale)/2,
                             (size.height()-platen.height()*scale)/2);
        auto screen=[&](QPointF mm){return (offset+QPointF(mm.x()*platen.width()*scale/bounds.width(),
                                                          mm.y()*platen.height()*scale/bounds.height())).toPoint();};
        auto dragBetween=[&](QPointF from,QPointF to){
            QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,screen(from));
            QTest::mouseMove(&view,screen(to));
            QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,screen(to));
        };
        const QRectF initial(30,40,60,80);
        for (const auto& pair : {std::pair{QPointF(30,80),QPointF(100,80)},
                                 std::pair{QPointF(90,80),QPointF(20,80)},
                                 std::pair{QPointF(60,40),QPointF(60,130)},
                                 std::pair{QPointF(60,120),QPointF(60,30)}}) {
            view.showImage(platen,true,bounds,initial); edited=initial;
            dragBetween(pair.first,pair.second);
            if(pair.first.x()==30) require(near(edited.width(),12.7) && near(edited.right(),90) && near(edited.height(),80),"Left edge minimum");
            if(pair.first.x()==90) require(near(edited.width(),12.7) && near(edited.left(),30) && near(edited.height(),80),"Right edge minimum");
            if(pair.first.y()==40) require(near(edited.height(),12.7) && near(edited.bottom(),120) && near(edited.width(),60),"Top edge minimum");
            if(pair.first.y()==120) require(near(edited.height(),12.7) && near(edited.top(),40) && near(edited.width(),60),"Bottom edge minimum");
        }
        view.showImage(platen,true,bounds,initial); edited=initial;
        dragBetween(initial.bottomRight(),QPointF(10,10));
        require(near(edited.width(),12.7) && near(edited.height(),12.7) && edited.topLeft()==initial.topLeft(),"Corner minimum");
        const auto minimum=edited;
        dragBetween(minimum.center(),minimum.center()+QPointF(40,50));
        require(near(edited.width(),12.7) && near(edited.height(),12.7) && edited.left()>minimum.left()+30 && edited.top()>minimum.top()+40,"Minimum crop cannot move");
        const auto moved=edited;
        dragBetween(moved.bottomRight(),moved.bottomRight()+QPointF(30,30));
        require(edited.width()>40 && edited.height()>40 && edited.topLeft()==moved.topLeft(),"Minimum crop cannot expand");
        // A press in the outer margin of a small rectangle resizes the nearest
        // edge; it must never move the selection.
        const double outside=std::min(6.0,12.7*scale*platen.width()/bounds.width()/3+1.5);
        view.showImage(platen,true,bounds,minimum); edited=minimum;
        const QPoint leftEdge=screen(QPointF(minimum.left(),minimum.center().y()));
        QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,leftEdge-QPoint(int(outside),0));
        QTest::mouseMove(&view,leftEdge-QPoint(int(outside)+20,0));
        QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,leftEdge-QPoint(int(outside)+20,0));
        require(near(edited.right(),minimum.right()) && edited.width()>minimum.width()+5,"Outer margin moved the selection");
    }
    view.showImage({},false,{},{}); visibility(false,false);
    std::cout<<"Image view scroll bars, bounds, acquisition restoration and preview passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
