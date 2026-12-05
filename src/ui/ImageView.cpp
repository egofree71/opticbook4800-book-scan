// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Zoomable image view with a persistent, single rectangular selection.
 */
#include "ImageView.h"
#include "Scanner.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace book {
ImageView::ImageView(QWidget* parent): QWidget(parent),
    horizontalBar_(new QScrollBar(Qt::Horizontal,this)),
    verticalBar_(new QScrollBar(Qt::Vertical,this)) {
    setMinimumSize(320,280); setMouseTracking(true);
    horizontalBar_->setObjectName("horizontalImageScrollBar");
    verticalBar_->setObjectName("verticalImageScrollBar");
    horizontalBar_->setSingleStep(32);
    verticalBar_->setSingleStep(32);
    connect(horizontalBar_,&QScrollBar::valueChanged,this,[this](int value) {
        if (interactionEnabled_ && !horizontalBar_->isHidden() && acquisition_.isNull()) offset_.setX(-value);
        syncScrollBars(); update();
    });
    connect(verticalBar_,&QScrollBar::valueChanged,this,[this](int value) {
        if (interactionEnabled_ && !verticalBar_->isHidden() && acquisition_.isNull()) offset_.setY(-value);
        syncScrollBars(); update();
    });
    updateViewport();
}
void ImageView::showImage(QImage image, bool cropMode, QRectF bounds, QRectF crop) {
    image_=std::move(image); cropMode_=cropMode; bounds_=bounds; crop_=crop;
    dragging_=false; unsetCursor(); fit_=true; updateViewport(); update();
}
void ImageView::showAcquisition(QImage image) {
    acquisition_=std::move(image);
    dragging_=false;
    unsetCursor();
    updateViewport(); update();
}
void ImageView::clearAcquisition() { acquisition_={}; updateViewport(); update(); }
void ImageView::setInteractionEnabled(bool enabled) {
    interactionEnabled_=enabled;
    horizontalBar_->setEnabled(enabled);
    verticalBar_->setEnabled(enabled);
    if (!enabled) { dragging_=false; unsetCursor(); }
}
void ImageView::setCrop(QRectF crop) { crop_=crop; update(); }
QRectF ImageView::imageRect() const { return {offset_, QSizeF(image_.width()*scale_,image_.height()*scale_)}; }
QRectF ImageView::screenCrop() const {
    const auto r=imageRect();
    return {r.left()+(crop_.left()-bounds_.left())*r.width()/bounds_.width(),
            r.top()+(crop_.top()-bounds_.top())*r.height()/bounds_.height(),
            crop_.width()*r.width()/bounds_.width(),crop_.height()*r.height()/bounds_.height()};
}
QPointF ImageView::toMillimeters(QPointF p) const {
    const auto r=imageRect();
    return {bounds_.left()+(p.x()-r.left())*bounds_.width()/r.width(),
            bounds_.top()+(p.y()-r.top())*bounds_.height()/r.height()};
}
void ImageView::fitImage() {
    if (image_.isNull()) return;
    scale_=std::min(double(std::max(1,viewport_.width()-8))/image_.width(),
                    double(std::max(1,viewport_.height()-8))/image_.height());
    offset_={(viewport_.width()-image_.width()*scale_)/2,
             (viewport_.height()-image_.height()*scale_)/2};
}
void ImageView::updateViewport() {
    const bool page=acquisition_.isNull() && !image_.isNull() && !cropMode_ && !fit_;
    const int barWidth=verticalBar_->sizeHint().width();
    const int barHeight=horizontalBar_->sizeHint().height();
    const double imageWidth=image_.width()*scale_, imageHeight=image_.height()*scale_;
    bool horizontal=page && imageWidth>width();
    bool vertical=page && imageHeight>height();
    // One bar can reduce the available space enough to require the other.
    horizontal=horizontal || (vertical && imageWidth>width()-barWidth);
    vertical=vertical || (horizontal && imageHeight>height()-barHeight);
    viewport_=QRect(0,0,width()-(vertical?barWidth:0),height()-(horizontal?barHeight:0));
    horizontalBar_->setGeometry(0,viewport_.height(),viewport_.width(),barHeight);
    verticalBar_->setGeometry(viewport_.width(),0,barWidth,viewport_.height());
    horizontalBar_->setVisible(horizontal);
    verticalBar_->setVisible(vertical);
    // Transient acquisition pixels must not change the cached page transform.
    if (!acquisition_.isNull()) return;
    if (fit_) fitImage();
    syncScrollBars();
}
void ImageView::syncScrollBars() {
    if (!acquisition_.isNull()) return;
    if (image_.isNull() || cropMode_ || fit_) {
        const QSignalBlocker horizontalBlocker(horizontalBar_), verticalBlocker(verticalBar_);
        horizontalBar_->setRange(0,0);
        verticalBar_->setRange(0,0);
        return;
    }
    auto sync=[](QScrollBar* bar,double extent,int visible,double offset) {
        const double overflow=extent-visible;
        if (overflow<=0) offset=-overflow/2;
        else offset=std::clamp(offset,-overflow,0.0);
        // The offset is fractional at arbitrary zoom; integer bar positions
        // use logical pixels, with an exact clamp at the far edge.
        const QSignalBlocker blocker(bar);
        const int maximum=qCeil(std::max(0.0,overflow));
        bar->setRange(0,maximum);
        bar->setPageStep(visible);
        bar->setValue(offset<=-overflow && overflow>0?maximum:std::clamp(qRound(-offset),0,maximum));
        return offset;
    };
    offset_.setX(sync(horizontalBar_,image_.width()*scale_,viewport_.width(),offset_.x()));
    offset_.setY(sync(verticalBar_,image_.height()*scale_,viewport_.height(),offset_.y()));
}
void ImageView::fit() { if (!interactionEnabled_ || cropMode_ || !acquisition_.isNull()) return; fit_=true; updateViewport(); update(); }
void ImageView::zoomAt(double scale, QPointF p) {
    if (!interactionEnabled_ || cropMode_ || image_.isNull() || !acquisition_.isNull()) return;
    const double next=std::clamp(scale,0.005,16.0);
    // Keep the same image point under the mouse or viewport-center anchor.
    offset_=p-(p-offset_)*(next/scale_); scale_=next; fit_=false;
    updateViewport(); update();
}
void ImageView::zoom(double factor) { zoomAt(scale_*factor,QRectF(viewport_).center()); }
void ImageView::actualSize() { zoomAt(1,QRectF(viewport_).center()); }
void ImageView::resizeEvent(QResizeEvent*) { updateViewport(); }
void ImageView::paintEvent(QPaintEvent*) {
    QPainter painter(this); painter.fillRect(rect(),palette().color(QPalette::Window));
    painter.setClipRect(viewport_);
    if (!acquisition_.isNull()) {
        const double scale=std::min(double(std::max(1,width()-8))/acquisition_.width(),
                                    double(std::max(1,height()-8))/acquisition_.height());
        const QSizeF size(acquisition_.width()*scale,acquisition_.height()*scale);
        painter.setRenderHint(QPainter::SmoothPixmapTransform,scale<1);
        painter.drawImage(QRectF(QPointF((width()-size.width())/2,(height()-size.height())/2),size),acquisition_);
        return;
    }
    if (image_.isNull()) {
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(rect(),Qt::AlignCenter,tr("No image")); return;
    }
    const auto r=imageRect();
    const auto visible=r.intersected(QRectF(viewport_));
    if (!visible.isEmpty()) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform,scale_<1);
        // Paint only the visible source rectangle, avoiding a full scaled
        // intermediate image even at high acquisition resolutions.
        const QRectF source((visible.topLeft()-offset_)/scale_,visible.size()/scale_);
        painter.drawImage(visible,image_,source);
    }
    if (!cropMode_ || bounds_.isEmpty()) return;
    const auto c=screenCrop();
    QRegion shade(r.toAlignedRect()); shade-=QRegion(c.toAlignedRect());
    painter.save(); painter.setClipRegion(shade); painter.fillRect(rect(),QColor(0,0,0,85)); painter.restore();
    painter.setPen(QPen(QColor(36,132,227),2)); painter.setBrush(Qt::NoBrush); painter.drawRect(c);
    painter.setBrush(Qt::white);
    for (double x:{c.left(),c.center().x(),c.right()}) for(double y:{c.top(),c.center().y(),c.bottom()}) {
        if(x==c.center().x() && y==c.center().y()) continue;
        painter.drawRect(QRectF(x-3,y-3,6,6));
    }
}
void ImageView::wheelEvent(QWheelEvent* e) { zoomAt(scale_*std::pow(1.15,e->angleDelta().y()/120.0),e->position()); e->accept(); }
void ImageView::mousePressEvent(QMouseEvent* e) {
    if(!interactionEnabled_ || image_.isNull() || !acquisition_.isNull()) return;
    press_=e->position(); originalOffset_=offset_; originalCrop_=crop_; edges_=0;
    // Keep the full platen fitted during crop editing; only page views pan.
    if(!cropMode_ && (!horizontalBar_->isHidden() || !verticalBar_->isHidden()) &&
       (e->button()==Qt::MiddleButton || e->button()==Qt::LeftButton || e->button()==Qt::RightButton)) {
        dragging_=panning_=true; setCursor(Qt::ClosedHandCursor); return;
    }
    if(e->button()!=Qt::LeftButton || !cropMode_ || !cropEditable_) return;
    const auto c=screenCrop(); const auto p=e->position();
    if(!c.adjusted(-8,-8,8,8).contains(p)) return;
    // Keep a movable interior even when the fitted minimum rectangle is small.
    // A press in the outer margin always grabs the nearest edge, never moves.
    const double hitX=std::min(7.0,c.width()/3), hitY=std::min(7.0,c.height()/3);
    if(p.x()<=c.left()+hitX) edges_|=1;
    else if(p.x()>=c.right()-hitX) edges_|=2;
    if(p.y()<=c.top()+hitY) edges_|=4;
    else if(p.y()>=c.bottom()-hitY) edges_|=8;
    dragging_=true; panning_=false;
}
void ImageView::mouseMoveEvent(QMouseEvent* e) {
    if(!dragging_) return;
    if(panning_) { offset_=originalOffset_+e->position()-press_; syncScrollBars(); update(); return; }
    if(!cropEditable_) return;
    // Derive edits from the press-time rectangle, not the previous move,
    // so repeated mouse events do not accumulate rounding drift.
    const auto delta=toMillimeters(e->position())-toMillimeters(press_);
    auto c=originalCrop_;
    // Clamp in physical coordinates so the minimum is independent of display size.
    if(!edges_) {
        c.moveLeft(std::clamp(c.left()+delta.x(),bounds_.left(),bounds_.right()-c.width()));
        c.moveTop(std::clamp(c.top()+delta.y(),bounds_.top(),bounds_.bottom()-c.height()));
    } else {
        if(edges_&1) c.setLeft(std::clamp(c.left()+delta.x(),bounds_.left(),std::max(bounds_.left(),c.right()-MinimumScanExtentMm)));
        if(edges_&2) c.setRight(std::clamp(c.right()+delta.x(),std::min(bounds_.right(),c.left()+MinimumScanExtentMm),bounds_.right()));
        if(edges_&4) c.setTop(std::clamp(c.top()+delta.y(),bounds_.top(),std::max(bounds_.top(),c.bottom()-MinimumScanExtentMm)));
        if(edges_&8) c.setBottom(std::clamp(c.bottom()+delta.y(),std::min(bounds_.bottom(),c.top()+MinimumScanExtentMm),bounds_.bottom()));
    }
    crop_=c; update(); emit cropChanged(c);
}
void ImageView::mouseReleaseEvent(QMouseEvent*) {
    const bool changed = dragging_ && !panning_ && crop_ != originalCrop_;
    dragging_ = false;
    unsetCursor();
    // Live moves update the label and preview only; persistence is a
    // separate end-of-gesture event to avoid repeated disk synchronization.
    if (changed) emit cropCommitted();
}
}
