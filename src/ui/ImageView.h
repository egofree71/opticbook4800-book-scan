// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <QWidget>
#include <QImage>
#include <QRectF>

class QScrollBar;

namespace book {
/**
 * @brief Displays a fitted platen with a single crop, or a page with bounded zoom, pan and scroll bars.
 *
 * All operations run on the GUI thread. Crop geometry uses physical scanner
 * millimeters, independently of viewport size; no scanner access.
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
    /// Whether the current cached view contains image pixels.
    bool hasCachedImage() const { return !image_.isNull(); }
    /// Fit a page; maintain fit mode on subsequent viewport resizes. No effect in crop mode.
    void fit();
    /// Multiply page scale around the viewport center; no effect in crop mode.
    void zoom(double factor);
    /// One page pixel per logical widget coordinate; no effect in crop mode.
    void actualSize();
    /// Block mouse edits and page navigation, cancelling any active drag.
    void setInteractionEnabled(bool enabled);
    /// Set selection in scanner millimeters, without emitting user-edit signals.
    void setCrop(QRectF crop);
    /// Enable or disable mouse crop editing when interaction is enabled.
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
    /// Recompute the drawable area and bar visibility; preserve cached navigation during acquisition.
    void updateViewport();
    /// Clamp the page offset to the visible area and synchronize both scroll bars.
    void syncScrollBars();
    QRect viewport_; ///< Drawable logical rectangle, excluding visible scroll bars.
    QScrollBar* horizontalBar_;
    QScrollBar* verticalBar_;
    QImage image_;
    QImage acquisition_; ///< Transient immutable snapshot or complete unsaved image.
    QRectF bounds_, crop_, originalCrop_;
    QPointF offset_, press_, originalOffset_;
    double scale_=1; ///< Logical widget units per image pixel.
    bool interactionEnabled_=true;
    bool cropMode_=false, cropEditable_=true, fit_=true, dragging_=false, panning_=false;
    int edges_=0; ///< 1 left, 2 right, 4 top, 8 bottom; 0 moves the rectangle.
};
}
