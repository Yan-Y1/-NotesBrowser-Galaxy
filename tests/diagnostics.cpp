#include "browser.h"

// End-to-end checks and reproducible screenshots. Main uses an isolated settings store.
double Browser::benchSwitch(int rounds) {
    QVector<QString> keys = {"all", "stars"};
    for (int i = 0; i < library.counts.size(); ++i)
        if (library.counts.at(i))
            keys << topics().at(i).key;
    navigate("all");
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < rounds; ++i)
        navigate(keys.at(i % keys.size()));
    return timer.nsecsElapsed() / 1000000. / qMax(1, rounds);
}
bool Browser::checkMap() {
    homePage();
    if (!map->isVisible() || !map->layoutValid())
        return false;
    if (library.notes.isEmpty())
        return true;
    auto click = [this](QPointF pos) {
        QMouseEvent down(QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent up(QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(map, &down);
        QApplication::sendEvent(map, &up);
    };
    click(map->centerPoint());
    if (pages->currentWidget() != collection || results->items->rowCount() != noteCount())
        return false;
    for (int i = 0; i < library.counts.size(); ++i) {
        if (!library.counts.at(i))
            continue;
        homePage();
        click(map->labelPoint(i));
        if (pages->currentWidget() != collection || query.scope != topics().at(i).key ||
            results->items->rowCount() != library.counts.at(i))
            return false;
    }
    homePage();
    return true;
}

bool Browser::checkFilters() {
    navigate("all");
    if (results->items->rowCount() != noteCount())
        return false;
    navigate("stars");
    if (results->items->rowCount() != library.stars)
        return false;
    if (!noteCount())
        return true;
    homePage();
    const auto title = library.notes.at(0).title.simplified();
    search->setText(title.left(2) + "  " + title.right(2));
    search->returnPressed();
    if (reader->current() < 0 || reader->isHidden())
        return false;
    back();
    if (search->text().isEmpty() || reader->current() != -1)
        return false;
    search->setText("__no_match_7a04577__");
    updateResults();
    if (results->items->rowCount() != 0)
        return false;
    back();
    return pages->currentWidget() == home;
}

bool Browser::checkWorkflow() {
    if (!unattended || !noteCount())
        return false;
    navigate("all");
    QApplication::processEvents();
    const int id = results->items->id(0);
    const QString rel = library.notes.at(id).rel;
    const int original = library.notes.at(id).topic;
    const int change = (original + 1) % topics().size();
    assignTopic(id, topics().at(change).key);
    if (library.notes.at(id).topic != change)
        return false;
    assignTopic(id, {});
    if (library.notes.at(id).topic != original)
        return false;
    toggleSaved(id);
    navigate("saved");
    if (results->items->rowCount() != 1 || results->items->id(0) != id)
        return false;
    openNote(id);
    QApplication::processEvents();
    if (!reader->isVisible() || reader->current() != id)
        return false;
    reader->beginFind();
    if (!reader->closeFind())
        return false;
    toggleFocus();
    if (results->isVisible() || !reader->isVisible())
        return false;
    toggleFocus();
    if (noteCount() > 1) {
        openNote((id + 1) % noteCount(), true);
        back();
        if (reader->current() != id)
            return false;
    }
    closeNote();
    homePage();
    if (!state.recent.contains(rel))
        return false;
    navigate("recent");
    if (results->items->id(0) != id)
        return false;
    navigate("saved");
    toggleSaved(id);
    if (results->items->rowCount())
        return false;
    navigate("all");
    auto validGrid = [this] {
        results->doItemsLayout();
        const int w = results->viewport()->width();
        const int columns = qMax(1, w / 294);
        if (columns < 2 || results->items->rowCount() < columns)
            return true;
        const QRect last = results->visualRect(results->items->index(columns - 1));
        return last.top() == 0 && last.right() > w - 20;
    };
    if (!validGrid())
        return false;
    openNote(id);
    QApplication::processEvents();
    if (results->isVisible() && !validGrid())
        return false;
    closeNote();
    setList(true);
    QApplication::processEvents();
    if (!results->compact())
        return false;
    setList(false);
    homePage();
    return true;
}

void Browser::prepareShot(const QString &mode, const QString &term) {
    tip->hide();
    if (mode == "map" || mode == "shot") {
        homePage();
        return;
    }
    if (mode == "topic") {
        int topic = term.isEmpty() ? 1 : topicIndex(term);
        if (!library.counts.value(topic))
            topic = library.notes.isEmpty() ? 0 : library.notes.first().topic;
        navigate(topics().at(topic).key);
        return;
    }
    navigate("all");
    if (mode == "search" || mode == "empty") {
        search->setText(mode == "empty" ? "没有这个文件" : term.isEmpty() ? "FreeRTOS" : term);
        updateResults();
        search->setFocus();
        return;
    }
    if (mode == "rows") {
        setList(true);
        return;
    }
    if (mode == "preview" || mode == "read") {
        if (!term.isEmpty()) {
            search->setText(term);
            updateResults();
        }
        if (!results->items->rowCount())
            return;
        openNote(results->items->id(0));
        if (mode == "read")
            toggleFocus();
    }
    if (mode == "hover") {
        QMouseEvent event(QEvent::MouseMove, QPointF(56, 75), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(results->viewport(), &event);
    }
}

bool Browser::checkRefresh() {
    if (!unattended || !noteCount())
        return false;
    int id = 0;
    for (int i = 1; i < noteCount(); ++i)
        if (library.notes.at(i).size > library.notes.at(id).size)
            id = i;
    const auto &note = library.notes.at(id);
    const int topic = note.topic;
    const auto rel = note.rel;
    navigate(topics().at(topic).key);
    openNote(id);
    QApplication::processEvents();
    auto *scroll = reader->documentView()->verticalScrollBar();
    scroll->setValue(scroll->maximum() * 2 / 5);
    QPointer<QTextDocument> original = reader->documentView()->document();
    const int pixel = scroll->value();
    const int character = reader->documentView()->cursorForPosition(QPoint(15, 15)).position();
    QEventLoop wait;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, &wait, &QEventLoop::quit);
    connect(&watcher, &QFutureWatcher<Library>::finished, &wait, &QEventLoop::quit);
    timeout.start(10000);
    load(library.root, false);
    wait.exec();
    QApplication::processEvents();
    return timeout.isActive() && !loading && reader->current() == library.index(rel) &&
           query.scope == topics().at(topic).key && reusedCount() == noteCount() && original &&
           reader->documentView()->document() == original && scroll->value() == pixel &&
           reader->documentView()->cursorForPosition(QPoint(15, 15)).position() == character;
}

bool Browser::checkReader() {
    if (!unattended || !noteCount())
        return false;
    navigate("all");
    int failed = 0;
    for (int i = 0; i < noteCount(); ++i) {
        openNote(i);
        QApplication::processEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        auto *view = reader->documentView();
        if (view->findChildren<QTextDocument *>().size() > 1 || reader->current() != i)
            ++failed;
    }
    closeNote();
    return failed == 0;
}
