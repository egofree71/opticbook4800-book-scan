#pragma once
#include "Page.h"
#include <QObject>
#include <QRectF>

namespace book {
/** Owns the scanner on the worker thread. Cancellation is the sole cross-thread operation. */
class Worker : public QObject {
    Q_OBJECT
public:
    void openScanner();
    void shutdown();
    void pollButtons();
    void scan(Request request, Rotation rotation, int number);
    void save(QImage image, QString path, QString format, int quality);
    void remove(QString path);
    void rotateSaved(QImage image, QString path, int degrees);
    void arm() noexcept { scanner_.arm(); }
    void cancel() noexcept { scanner_.requestCancel(); }
signals:
    void shutDown();
    void opened(QRectF bounds, QString error);
    void polled(int button, QString error);
    void acquired(QImage image, QString error, bool cancelled);
    void saved(QString error);
    void removed(QString error);
    void rotated(QImage image, QString error);
private:
    Scanner scanner_;
    PageFileIdentity savedIdentity_;
    QString savedPath_, savedFormat_;
    int savedQuality_=95;
};
}
