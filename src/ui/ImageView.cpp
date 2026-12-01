/** @file
 * @brief Zoomable image view with a persistent, single rectangular selection.
 */
#include "ImageView.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QResizeEvent>
#include <algorithm>
#include <cmath>

namespace book {
ImageView::ImageView(QWidget* parent): QWidget(parent) {
    setMinimumSize(320,280); setMouseTracking(true);
}
void ImageView::showImage(QImage image, bool cropMode, QRectF bounds, QRectF crop) {
    image_=std::move(image); cropMode_=cropMode; bounds_=bounds; crop_=crop;
    dragging_=false; unsetCursor(); fit_=true; fitImage(); update();
}
void ImageView::showAcquisition(QImage image) {
    acquisition_=std::move(image);
    dragging_=false;
    unsetCursor();
    update();
}
void ImageView::clearAcquisition() { acquisition_={}; update(); }
void ImageView::setInteractionEnabled(bool enabled) {
    interactionEnabled_=enabled;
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
    scale_=std::min(double(std::max(1,width()-8))/image_.width(),double(std::max(1,height()-8))/image_.height());
    offset_={(width()-image_.width()*scale_)/2,(height()-image_.height()*scale_)/2};
}
void ImageView::fit() { if (!interactionEnabled_ || cropMode_ || !acquisition_.isNull()) return; fit_=true; fitImage(); update(); }
void ImageView::zoomAt(double scale, QPointF p) {
    if (!interactionEnabled_ || cropMode_ || image_.isNull() || !acquisition_.isNull()) return;
    const double next=std::clamp(scale,0.005,16.0);
    // Keep the same image point under the mouse or viewport-center anchor.
    offset_=p-(p-offset_)*(next/scale_); scale_=next; fit_=false; update();
}
void ImageView::zoom(double factor) { zoomAt(scale_*factor,rect().center()); }
void ImageView::actualSize() { zoomAt(1,rect().center()); }
void ImageView::resizeEvent(QResizeEvent*) { if (fit_) fitImage(); }
void ImageView::paintEvent(QPaintEvent*) {
    QPainter painter(this); painter.fillRect(rect(),palette().color(QPalette::Window));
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
    const auto visible=r.intersected(rect());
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
    if(!cropMode_ && (e->button()==Qt::MiddleButton || e->button()==Qt::LeftButton || e->button()==Qt::RightButton)) {
        dragging_=panning_=true; fit_=false; setCursor(Qt::ClosedHandCursor); return;
    }
    if(e->button()!=Qt::LeftButton || !cropMode_ || !cropEditable_) return;
    const auto c=screenCrop(); const auto p=e->position();
    if(!c.adjusted(-8,-8,8,8).contains(p)) return;
    if(std::abs(p.x()-c.left())<=7) edges_|=1;
    else if(std::abs(p.x()-c.right())<=7) edges_|=2;
    if(std::abs(p.y()-c.top())<=7) edges_|=4;
    else if(std::abs(p.y()-c.bottom())<=7) edges_|=8;
    dragging_=true; panning_=false;
}
void ImageView::mouseMoveEvent(QMouseEvent* e) {
    if(!dragging_) return;
    if(panning_) { offset_=originalOffset_+e->position()-press_; update(); return; }
    if(!cropEditable_) return;
    // Derive edits from the press-time rectangle, not the previous move,
    // so repeated mouse events do not accumulate rounding drift.
    const auto delta=toMillimeters(e->position())-toMillimeters(press_);
    auto c=originalCrop_;
    // Software policy: the crop must remain inside the platen and at least
    // 1 mm wide and high. Edge bits also support dragging a corner.
    if(!edges_) {
        c.moveLeft(std::clamp(c.left()+delta.x(),bounds_.left(),bounds_.right()-c.width()));
        c.moveTop(std::clamp(c.top()+delta.y(),bounds_.top(),bounds_.bottom()-c.height()));
    } else {
        if(edges_&1) c.setLeft(std::clamp(c.left()+delta.x(),bounds_.left(),c.right()-1));
        if(edges_&2) c.setRight(std::clamp(c.right()+delta.x(),c.left()+1,bounds_.right()));
        if(edges_&4) c.setTop(std::clamp(c.top()+delta.y(),bounds_.top(),c.bottom()-1));
        if(edges_&8) c.setBottom(std::clamp(c.bottom()+delta.y(),c.top()+1,bounds_.bottom()));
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
