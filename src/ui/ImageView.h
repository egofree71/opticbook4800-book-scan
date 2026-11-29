#pragma once
#include <QWidget>
#include <QImage>
#include <QRectF>

namespace book {
/** Displays a single image. Crop coordinates are in scanner millimeters, independent of zoom. */
class ImageView : public QWidget {
    Q_OBJECT
public:
    explicit ImageView(QWidget* parent=nullptr);
    /** Display cached pixels; bounds and crop are scanner millimeters in crop mode. */
    void showImage(QImage image, bool cropMode, QRectF bounds, QRectF crop);
    void fit();
    void zoom(double factor);
    void actualSize();
    void setCrop(QRectF crop);
    void setCropEditable(bool enabled) { cropEditable_=enabled; }
signals:
    void cropChanged(QRectF crop);
    void cropCommitted();
protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
private:
    QRectF imageRect() const;
    QRectF screenCrop() const;
    QPointF toMillimeters(QPointF point) const;
    void zoomAt(double scale, QPointF point);
    void fitImage();
    QImage image_;
    QRectF bounds_, crop_, originalCrop_;
    QPointF offset_, press_, originalOffset_;
    double scale_=1;
    bool cropMode_=false, cropEditable_=true, fit_=true, dragging_=false, panning_=false;
    int edges_=0; // 1 left, 2 right, 4 top, 8 bottom; 0 moves the rectangle.
};
}
