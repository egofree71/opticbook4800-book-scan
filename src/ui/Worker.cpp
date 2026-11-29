/** @file
 * @brief Worker-thread operations and error translation for the GUI.
 */
#include "Worker.h"
#include <QFile>
namespace book {
void Worker::shutdown() { scanner_.close(); emit shutDown(); }
void Worker::openScanner() {
    try { scanner_.open(); const auto b=scanner_.platen(); emit opened(QRectF(QPointF(b.left,b.top),QPointF(b.right,b.bottom)), {}); }
    catch (const std::exception& e) { scanner_.close(); emit opened({}, QString::fromUtf8(e.what())); }
}
void Worker::pollButtons() {
    try { emit polled(int(scanner_.poll()), {}); }
    catch (const std::exception& e) { emit polled(0,QString::fromUtf8(e.what())); }
}
void Worker::scan(Request request, Rotation rotation, int number) {
    try {
        auto image=toImage(scanner_.acquire(request));
        if (!request.preview) rotatePage(image, rotation, number);
        emit acquired(std::move(image),{},false);
    } catch (const ScanError& e) { emit acquired({},QString::fromUtf8(e.what()),e.status()==SANE_STATUS_CANCELLED); }
    catch (const std::exception& e) { emit acquired({},QString::fromUtf8(e.what()),false); }
}
void Worker::save(QImage image, QString path, QString format, int quality) {
    try { savePage(image,path,format,quality); emit saved({}); }
    catch (const std::exception& e) { emit saved(QString::fromUtf8(e.what())); }
}
void Worker::remove(QString path) {
    QFile file(path);
    if (file.remove()) emit removed({});
    else emit removed(file.errorString());
}
}
