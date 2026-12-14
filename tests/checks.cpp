#include "library.h"
#include "reader.h"
#include "topicmap.h"
#include <cstdio>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #expr);                          \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

static bool put(QString path, QString content) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(content.toUtf8()) == content.toUtf8().size();
}
static void mouse(QWidget &w, QEvent::Type type, QPointF local) {
    QMouseEvent e(type, local, Qt::LeftButton,
                  type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&w, &e);
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    const QString root = tmp.filePath("笔记");
    CHECK(put(root + "/C++/笔记.md",
              "# 这是标题\n\nstd::unique_ptr<QWidget> id_name;\n\n#知识点 详解\n[[相关|参考]]\n![[图.png]]"));
    CHECK(put(root + "/C++/相关.md", "# Qt 线程\n\nQThread 对象和信号与槽"));
    CHECK(put(root + "/嵌入式/相关.md", "FreeRTOS 线程调度"));
    CHECK(put(root + "/嵌入式/线程.md", "任务调度"));
    CHECK(put(root + "/.obsidian/skip.md", "ignore"));
    CHECK(put(root + "/node_modules/special/skip.txt", "ignore"));
    CHECK(put(root + "/_笔记工具/test.cpp", "ignore"));
    CHECK(put(root + "/嵌入式/图.png", ""));
    QImage fixture(800, 400, QImage::Format_ARGB32);
    fixture.fill(Qt::cyan);
    CHECK(fixture.save(root + "/C++/图.png"));
    CHECK(put(root + "/main.cpp", "int thread_id = 5;"));
    CHECK(put(root + "/0.txt", "一个独立笔记"));
    CHECK(put(root + "/1.md", "---\ntags: [sensor]\n---\n# UART 协议\n串口"));
    Library lib = Library::scan(root, {}, {});
    CHECK(lib.notes.size() == 7 && lib.stars == 0);
    CHECK(lib.index("Main.cpp") >= 0);
    CHECK(lib.notes.at(lib.index("1.md")).title == "UART 协议");
    const int id = lib.index("C++/笔记.md");
    CHECK(id >= 0);
    CHECK(lib.resolveNote(id, "相关") == lib.index("C++/相关.md"));
    CHECK(lib.resolveNote(id, "../嵌入式/相关.md") == lib.index("嵌入式/相关.md"));
    CHECK(lib.resolveNote(lib.index("0.txt"), "相关") == -1);
    CHECK(lib.resolveImage(id, "图.png") == root + "/C++/图.png");
    CHECK(lib.resolveImage(id, "../嵌入式/图.png") == root + "/嵌入式/图.png");
    CHECK(lib.resolveImage(id, "https://invalid/图.png").isEmpty());
    ReadingState state;
    state.restore(root);
    Query query;
    query.text = "qwidget id_name";
    auto results = searchNotes(lib, state, query);
    CHECK(results.size() == 1 && results.first().id == id);
    query.text = "\"unique_ptr<QWidget>\"";
    CHECK(searchNotes(lib, state, query).size() == 1);
    query.text = "线程";
    results = searchNotes(lib, state, query);
    CHECK(results.size() == 3 && results.first().id == lib.index("嵌入式/线程.md"));
    query.text = "thread_id";
    CHECK(searchNotes(lib, state, query).size() == 1);
    state.opened("main.cpp");
    state.opened("0.txt");
    state.opened("main.cpp");
    state.favorites.insert("1.md");
    state.assigned.insert("1.md", "rtos");
    state.positions["main.cpp"] = .25;
    state.save();
    state.restore(tmp.filePath("另一目录"));
    CHECK(state.favorites.isEmpty() && state.recent.isEmpty());
    state.restore(root);
    CHECK(state.assigned.value("1.md") == "rtos");
    CHECK(state.favorites.contains("1.md") && state.recent.size() == 2 &&
          state.positions.value("main.cpp") == .25);
    query.text.clear();
    query.scope = "recent";
    CHECK(searchNotes(lib, state, query).first().id == lib.index("main.cpp"));
    query.scope = "saved";
    CHECK(searchNotes(lib, state, query).size() == 1);
    auto updated = Library::scan(root, {}, lib);
    CHECK(updated.reused == 7);
    CHECK(put(root + "/1.md", "串口测试 UART"));
    updated = Library::scan(root, {}, lib);
    CHECK(updated.reused == 6 && updated.notes.size() == lib.notes.size());
    const auto &note = updated.notes.at(updated.index("1.md"));
    updated.categorize({{"1.md", {"qt", note.modified / 1000}}});
    CHECK(updated.notes[updated.index("1.md")].topic == topicIndex("qt"));
    updated.categorize({{"1.md", {"qt", note.modified / 1000}}}, state.assigned);
    CHECK(updated.notes.at(updated.index("1.md")).topic == topicIndex("rtos"));
    updated.categorize({});
    CHECK(updated.notes[updated.index("1.md")].topic == updated.notes[updated.index("1.md")].localTopic);
    std::puts("Index, incremental refresh, ranking, scope, state and resolution passed.");
    Reader reader(lib, state);
    reader.setAttribute(Qt::WA_DontShowOnScreen);
    reader.resize(420, 570);
    reader.show();
    QString link;
    int linked = -1;
    reader.follow = [&](int dest, QString anchor) {
        linked = dest;
        link = anchor;
    };
    reader.display(id, 0, {"unique_ptr"});
    app.processEvents();
    auto *view = reader.documentView();
    CHECK(view->toPlainText().contains("参考"));
    CHECK(view->toPlainText().contains("id_name"));
    CHECK(view->extraSelections().size() == 1);
    int pictures = 0;
    for (auto b = view->document()->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            auto fmt = it.fragment().charFormat();
            if (fmt.isAnchor() && !fmt.isImageFormat())
                reader.openLink(QUrl(fmt.anchorHref()));
            if (fmt.isImageFormat()) {
                ++pictures;
                const auto image = fmt.toImageFormat();
                std::printf("img %s %g %g, vp %d, src %d\n", qPrintable(image.name()), image.width(),
                            image.height(), view->viewport()->width(),
                            view->document()
                                ->resource(QTextDocument::ImageResource, QUrl(image.name()))
                                .value<QImage>()
                                .width());
                CHECK(image.isAnchor() && image.anchorHref() == image.name());
                CHECK(image.width() > 50 && image.width() <= view->viewport()->width());
                CHECK(image.width() == 2 * image.height());
            }
        }
    }
    CHECK(linked == lib.index("C++/相关.md"));
    CHECK(pictures == 1);
    // Confirm the rendered image itself is a clickable target.
    const auto imagePosition = view->toPlainText().indexOf(QChar::ObjectReplacementCharacter);
    CHECK(imagePosition >= 0);
    QTextCursor imageCursor(view->document());
    imageCursor.setPosition(imagePosition);
    QPoint pt = view->cursorRect(imageCursor).center() + QPoint(5, 0);
    CHECK(view->anchorAt(pt) == "picture:/0");
    reader.beginFind();
    CHECK(reader.closeFind());
    CHECK(!reader.closeFind());
    reader.display(lib.index("main.cpp"), 0, {});
    CHECK(view->toPlainText() == "int thread_id = 5;");
    reader.reset();
    app.processEvents();
    CHECK(view->toPlainText().isEmpty());
    for (int i = 0; i < 20; ++i) {
        reader.display(id, .5, {});
        app.processEvents();
        reader.reset();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    std::printf("Resident viewer documents: %d\n", view->findChildren<QTextDocument *>().size());
    CHECK(view->findChildren<QTextDocument *>().size() <= 1);
    std::puts("Markdown, local image sizing, link target, highlights and code passed.");
    Library demo;
    for (int i = 0; i < topics().size(); ++i) {
        Note n;
        n.title = topics().at(i).name;
        n.topic = i;
        n.modified = 1;
        demo.notes << n;
        demo.counts << i + 1;
    }
    demo.stars = 5;
    TopicMap map;
    map.setAttribute(Qt::WA_DontShowOnScreen);
    map.setPaused(true);
    map.bind(demo);
    map.show();
    app.processEvents();
    QString target;
    map.navigate = [&](QString key) { target = key; };
    int tested = 0;
    for (QSize size : {QSize(800, 330), QSize(1240, 502), QSize(1440, 730), QSize(1120, 540), QSize(960, 474),
                       QSize(800, 365), QSize(1200, 820)}) {
        map.resize(size);
        app.processEvents();
        for (int tilt : {-100, 0, 80, 175})
            for (int zoom : {-480, 0, 480}) {
                map.resetView();
                QWheelEvent wheel(QPointF(), QPointF(), QPoint(), QPoint(0, zoom), Qt::NoButton,
                                  Qt::NoModifier, Qt::NoScrollPhase, false);
                QApplication::sendEvent(&map, &wheel);
                const auto center = map.centerPoint();
                mouse(map, QEvent::MouseButtonPress, center);
                for (int i = 0; i < 21; ++i) {
                    mouse(map, QEvent::MouseMove, center + QPointF(i * 51, tilt));
                    if (!map.layoutValid()) {
                        std::fprintf(stderr, "Overlap %dx%d tilt=%d zoom=%d i=%d\n", size.width(),
                                     size.height(), tilt, zoom, i);
                        map.grab().save("failed.png");
                        return 1;
                    }
                    ++tested;
                }
                mouse(map, QEvent::MouseButtonRelease, center);
            }
        map.resetView();
        for (int i = 0; i < topics().size(); ++i) {
            mouse(map, QEvent::MouseButtonPress, map.labelPoint(i));
            mouse(map, QEvent::MouseButtonRelease, map.labelPoint(i));
            CHECK(target == topics().at(i).key);
        }
        mouse(map, QEvent::MouseButtonPress, map.centerPoint());
        mouse(map, QEvent::MouseButtonRelease, map.centerPoint());
        CHECK(target == "all");
    }
    std::printf("%d camera and label layouts passed.\n", tested);
    return 0;
}
