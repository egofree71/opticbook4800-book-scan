#pragma once
#include <QWidget>
#include <QImage>
#include <QRectF>

namespace book {
/**
 * @brief Displays cached pixels with zoom, pan and an optional single crop.
 *
 * All operations run on the GUI thread. Crop geometry uses physical scanner
 * millimeters, independently of viewport size or zoom; no scanner access.
 */
class ImageView : public QWidget {
    Q_OBJECT
public:
    explicit ImageView(QWidget* parent=nullptr);
    /**
     * @brief Switch the displayed image and reset to fit mode.
     * @param image Cached pixels; null means show an empty view.
     * @param cropMode Enable selection overlay for the full-platen preview.
     * @param bounds Full physical platen rectangle in millimeters.
     * @param crop Selection in the same coordinates; ignored outside crop mode.
     * @pre In crop mode with an image, bounds are nonempty and crop is within them.
     */
    void showImage(QImage image, bool cropMode, QRectF bounds, QRectF crop);
    /// Temporarily display fitted acquisition pixels without replacing the cached view.
    void showAcquisition(QImage image);
    /// Restore the cached image, crop and navigation state.
    void clearAcquisition();
    /// Whether the current cached view contains navigable image pixels.
    bool hasCachedImage() const { return !image_.isNull(); }
    /// Fit the entire image; maintain fit mode on subsequent viewport resizes.
    void fit();
    /// Multiply current scale around the viewport center; exits fit mode.
    void zoom(double factor);
    /// One image pixel per logical widget coordinate; exits fit mode.
    void actualSize();
    /// Block navigation and cancel any active drag while an acquisition is pending.
    void setNavigationEnabled(bool enabled);
    /// Set selection in scanner millimeters, without emitting user-edit signals.
    void setCrop(QRectF crop);
    /// Enable or disable mouse crop editing independently of navigation.
    void setCropEditable(bool enabled) { cropEditable_=enabled; }
signals:
    /// Live geometry update in millimeters during a mouse edit.
    void cropChanged(QRectF crop);
    /// A changed selection was released; persist once, not on each mouse move.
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
    /// Inverse viewport transform; requires a nonempty image and bounds.
    QPointF toMillimeters(QPointF point) const;
    void zoomAt(double scale, QPointF point);
    void fitImage();
    QImage image_;
    QImage acquisition_; ///< Transient immutable snapshot or complete unsaved image.
    QRectF bounds_, crop_, originalCrop_;
    QPointF offset_, press_, originalOffset_;
    double scale_=1; ///< Logical widget units per image pixel.
    bool navigationEnabled_=true;
    bool cropMode_=false, cropEditable_=true, fit_=true, dragging_=false, panning_=false;
    int edges_=0; ///< 1 left, 2 right, 4 top, 8 bottom; 0 moves the rectangle.
};
}
