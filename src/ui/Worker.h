#pragma once
#include "Page.h"
#include <QObject>
#include <QRectF>
#include <optional>

namespace book {
/** Owns the scanner on the worker thread. Only arm() and cancel() may be called from another thread. */
class Worker : public QObject {
    Q_OBJECT
public:
    void openScanner();
    void shutdown();
    void pollButtons();
    /** Query the backend worker activity without polling any physical button. */
    void pollBusy();
    /** Invalidate the only eligible deletion/rotation target. */
    void forgetLastPage() { lastPage_.reset(); }
    /** Resolve output on this thread, then acquire and orient one image. */
    void scan(Request request, Rotation rotation, OutputSettings output);
    /** Publish one complete page; a failed publication keeps the preceding target. */
    void save(QImage image, QString path, QString format, int quality);
    /** Remove the last published page only if its identity still matches. */
    void remove();
    void rotateSaved(QImage image, int degrees);
    void arm() noexcept { scanner_.arm(); }
    void cancel() noexcept { scanner_.requestCancel(); }
signals:
    void shutDown();
    void opened(QRectF bounds, QString error);
    void polled(int button, QString error);
    void busyPolled(bool busy, QString error);
    void destinationPrepared(QString path);
    void acquired(QImage image, QString error, bool cancelled);
    void saved(QString error);
    void publicationWarning(QString message);
    void removed(QString error);
    void rotated(QImage image, QString error);
private:
    Scanner scanner_;
    struct LastPage {
        QString path, format;
        int quality;
        PageFileIdentity identity;
    };
    std::optional<LastPage> lastPage_;
};
}
