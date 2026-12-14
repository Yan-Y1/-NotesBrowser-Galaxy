#include "browser.h"
#include "ai.h"
#include <QtConcurrent/QtConcurrentRun>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

struct Classification {
    AiConfig config;
    QHash<QString, AiEntry> cache;
    AiClassifier client;
    bool busy = false;

    QVector<AiItem> pending(const Library &lib, const ReadingState &state) const {
        QVector<AiItem> items;
        for (int i = 0; i < lib.notes.size(); ++i) {
            const auto &n = lib.notes.at(i);
            if (state.assigned.contains(n.rel))
                continue;
            const auto it = cache.constFind(n.rel);
            if (it != cache.constEnd() && it->mtime == n.modified / 1000)
                continue;
            AiItem item;
            item.id = i;
            item.rel = n.rel;
            item.title = n.title;
            item.excerpt = n.text.left(320);
            items << item;
        }
        return items;
    }
};

class WindowBar final : public QWidget {
public:
    WindowBar() {
        setObjectName("bar");
        setAttribute(Qt::WA_StyledBackground);
        setFixedHeight(68);
    }
    void maximize() {
        if (window()->isMaximized())
            window()->showNormal();
        else
            window()->showMaximized();
    }

protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton)
            return;
        dragging = true;
        offset = e->globalPos() - window()->frameGeometry().topLeft();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!dragging || !(e->buttons() & Qt::LeftButton))
            return;
        if (window()->isMaximized()) {
            double ratio = double(e->pos().x()) / width();
            window()->showNormal();
            offset.setX(qRound(window()->width() * ratio));
        }
        window()->move(e->globalPos() - offset);
    }
    void mouseReleaseEvent(QMouseEvent *) override { dragging = false; }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        dragging = false;
        if (e->button() == Qt::LeftButton)
            maximize();
    }

private:
    QPoint offset;
    bool dragging = false;
};

namespace {
class SortBox : public QComboBox {
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter p(this);
        Art::glyph(p, {width() - 23., height() / 2. - 7., 14, 14}, Art::Down, QColor("#b2c1e0"));
    }
};
QFrame *separator(int height) {
    auto *line = new QFrame();
    line->setFixedSize(1, height);
    line->setStyleSheet("background:#29344f");
    return line;
}
} // namespace

Browser::Browser(QString initialRoot, bool automation)
    : unattended(automation), firstRoot(std::move(initialRoot)), ai(new Classification),
      settings(QSettings::defaultFormat(), QSettings::UserScope, "NotesBrowser", "NotesBrowser") {
    setObjectName("Browser");
    setWindowTitle("星图笔记");
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window | Qt::WindowMinMaxButtonsHint);
    setMinimumSize(800, 510);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    makeHeader(layout);
    pages = new QStackedWidget;
    layout->addWidget(pages, 1);
    makeHome();
    makeLibrary();
    tip = new QLabel(this);
    tip->setObjectName("notice");
    tip->setTextFormat(Qt::PlainText);
    tip->setWordWrap(true);
    tip->setAlignment(Qt::AlignCenter);
    tip->hide();
    tipTimer.setSingleShot(true);
    connect(&tipTimer, &QTimer::timeout, tip, &QLabel::hide);
    connectActions();
    registerKeys();

    const auto screen = QGuiApplication::primaryScreen()->availableGeometry();
    resize(QSize(1440, 920).boundedTo(screen.size() - QSize(40, 40)).expandedTo(minimumSize()));
    if (!unattended) {
        if (settings.contains("geometryV2"))
            restoreGeometry(settings.value("geometryV2").toByteArray());
        reader->setPointSize(settings.value("readerFont", 15).toInt());
        map->setPaused(!settings.value("motion", true).toBool());
    }
    setList(!unattended && settings.value("compactList", false).toBool());
    pages->setCurrentWidget(home);
    updateTabs();
    adjustLayout();
}
Browser::~Browser() = default;

void Browser::makeHeader(QVBoxLayout *layout) {
    top = new WindowBar;
    auto *bar = new QHBoxLayout(top);
    bar->setContentsMargins(22, 0, 10, 0);
    bar->setSpacing(5);
    auto *brand = new QLabel;
    brand->setPixmap(windowIcon().pixmap(36, 36));
    brand->setFixedSize(37, 40);
    brand->setAlignment(Qt::AlignCenter);
    brand->setAttribute(Qt::WA_TransparentForMouseEvents);
    bar->addWidget(brand);
    auto *title = new QLabel("星图笔记");
    title->setObjectName("wordmark");
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    bar->addWidget(title);
    bar->addSpacing(18);
    auto tab = [&](Art::Glyph symbol, QString text, QString key) {
        auto *button = new QPushButton(Art::icon(symbol), " " + text);
        button->setObjectName("tab");
        button->setCursor(Qt::PointingHandCursor);
        button->setCheckable(true);
        button->setIconSize({18, 18});
        button->setFixedHeight(37);
        button->setToolTip(text + "  ·  " + key);
        button->setAccessibleName(text);
        button->setProperty("caption", " " + text);
        bar->addWidget(button);
        return button;
    };
    mapTab = tab(Art::Orbit, "星图", "Ctrl+1");
    listTab = tab(Art::Books, "笔记库", "Ctrl+2");
    savedTab = tab(Art::Bookmark, "收藏", "Ctrl+3");
    bar->addStretch(1);
    search = new QLineEdit;
    search->setObjectName("search");
    search->setAccessibleName("搜索笔记");
    search->setPlaceholderText("搜索标题、正文、标签或路径");
    search->setClearButtonEnabled(true);
    search->setFixedHeight(39);
    search->addAction(Art::icon(Art::Search, QColor("#93a5cc")), QLineEdit::LeadingPosition);
    search->setToolTip("多个关键词用空格分隔，用双引号搜索完整短语。按 Enter 阅读首条结果。");
    keycap = new QLabel("Ctrl  K", search);
    keycap->setObjectName("keycap");
    keycap->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *keys = new QHBoxLayout(search);
    keys->setContentsMargins(0, 0, 11, 0);
    keys->addWidget(keycap, 0, Qt::AlignRight | Qt::AlignVCenter);
    bar->addWidget(search, 8);
    bar->addStretch(1);
    refreshBtn = Art::tool(Art::Refresh, "刷新笔记  ·  F5");
    folderBtn = Art::tool(Art::Folder, "切换笔记目录");
    options = Art::tool(Art::Sliders, "设置与快捷键");
    for (auto *button : {refreshBtn, folderBtn, options})
        bar->addWidget(button);
    bar->addSpacing(5);
    bar->addWidget(separator(20));
    bar->addSpacing(4);
    auto *minimize = Art::tool(Art::Hide, "最小化");
    maximize = Art::tool(Art::Maximize, "最大化 / 还原");
    auto *close = Art::tool(Art::Close, "关闭");
    close->setObjectName("winClose");
    for (auto *button : {minimize, maximize, close}) {
        button->setIconSize({16, 16});
        bar->addWidget(button);
    }
    connect(minimize, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximize, &QPushButton::clicked, top, &WindowBar::maximize);
    connect(close, &QPushButton::clicked, this, &QWidget::close);
    layout->addWidget(top);
}

void Browser::makeHome() {
    home = new QWidget;
    home->setObjectName("home");
    auto *layout = new QVBoxLayout(home);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    map = new TopicMap;
    layout->addWidget(map, 1);
    shelf = new QuickShelf;
    layout->addWidget(shelf);
    pages->addWidget(home);
}

void Browser::makeLibrary() {
    collection = new QWidget;
    auto *layout = new QHBoxLayout(collection);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    side = new TopicSidebar;
    layout->addWidget(side);
    hs = new QSplitter(Qt::Horizontal);
    hs->setChildrenCollapsible(false);
    hs->setHandleWidth(7);
    auto *right = new QVBoxLayout;
    right->setContentsMargins(11, 14, 13, 12);
    right->addWidget(hs);
    layout->addLayout(right, 1);
    resultsPanel = new QWidget;
    auto *body = new QVBoxLayout(resultsPanel);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(5);
    heading = new LibraryHeading;
    auto *banner = new QHBoxLayout;
    banner->setContentsMargins(7, 0, 15, 4);
    banner->addWidget(heading);
    body->addLayout(banner);
    auto *toolbar = new QHBoxLayout;
    toolbar->setContentsMargins(5, 0, 15, 0);
    toolbar->setSpacing(5);
    backButton = Art::tool(Art::Back, "返回  ·  Alt+←", 31);
    summary = new QLabel;
    summary->setObjectName("resultSummary");
    summary->setStyleSheet("font-size:14px;color:#e1e7fb;font-weight:600;");
    summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    toolbar->addWidget(backButton);
    toolbar->addWidget(summary, 1);
    allResults = new QPushButton("搜全部");
    allResults->setObjectName("link");
    allResults->setCursor(Qt::PointingHandCursor);
    toolbar->addWidget(allResults);
    order = new SortBox;
    order->setAccessibleName("结果排序");
    order->addItems({"智能排序", "最近修改", "标题顺序"});
    order->setFixedSize(107, 32);
    toolbar->addWidget(order);
    toolbar->addSpacing(4);
    grid = Art::tool(Art::Grid, "卡片视图", 32);
    list = Art::tool(Art::Rows, "紧凑列表", 32);
    grid->setCheckable(true);
    list->setCheckable(true);
    toolbar->addWidget(grid);
    toolbar->addWidget(list);
    body->addLayout(toolbar);
    results = new ResultView(library, state);
    results->setMinimumWidth(305);
    body->addWidget(results, 1);
    hs->addWidget(resultsPanel);
    reader = new Reader(library, state);
    hs->addWidget(reader);
    reader->hide();
    hs->setStretchFactor(0, 3);
    hs->setStretchFactor(1, 2);
    connect(hs, &QSplitter::splitterMoved, this, [this](int, int) {
        if (!unattended && reader->isVisible() && resultsPanel->isVisible())
            settings.setValue("readerWidth", reader->width());
    });
    pages->addWidget(collection);
    settingsMenu = new QMenu(this);
    aiAction = settingsMenu->addAction(Art::icon(Art::Orbit), "AI 归类设置", this, &Browser::openAiSettings);
    rootAction = settingsMenu->addAction(Art::icon(Art::Folder), "打开笔记目录", this, [this] {
        if (!library.root.isEmpty())
            QDesktopServices::openUrl(QUrl::fromLocalFile(library.root));
    });
    settingsMenu->addSeparator();
    motionAction = settingsMenu->addAction("星图动效");
    motionAction->setCheckable(true);
    connect(motionAction, &QAction::triggered, this, [this](bool on) { map->setPaused(!on); });
    settingsMenu->addAction("清空最近阅读", this, [this] {
        if (state.recent.isEmpty()) {
            notify("还没有阅读记录");
            return;
        }
        if (QMessageBox::question(this, "清空最近阅读",
                                  "清除当前笔记库的阅读记录和进度？笔记与收藏都会保留。",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        closeNote(false);
        state.recent.clear();
        state.positions.clear();
        state.save();
        side->updateCounts(library, state);
        shelf->setNotes(library, state);
        if (query.scope == "recent")
            updateResults();
    });
    settingsMenu->addSeparator();
    settingsMenu->addAction("快捷键与使用说明", this, [this] {
        QMessageBox box(QMessageBox::Information, "星图笔记",
                        "<h3>常用操作</h3>"
                        "<p>点击星球浏览主题，点击中心查看全部笔记。拖动旋转，滚轮缩放。</p>"
                        "<p>单击笔记预览，双击打开原文件。点击书签收藏笔记，右键可指定主题。</p>"
                        "<p><b>Ctrl + 1 / 2 / 3</b>　星图、笔记库、收藏<br>"
                        "<b>Ctrl + K</b>　搜索笔记，空格分词，双引号匹配短语<br>"
                        "<b>Ctrl + F</b>　文内查找　　 <b>Ctrl + D</b>　收藏<br>"
                        "<b>Alt + ↑ / ↓</b>　上一篇、下一篇<br>"
                        "<b>F11</b>　专注阅读　　 <b>F5</b>　刷新<br>"
                        "<b>Esc</b>　逐层返回　　 <b>Alt + ←</b>　返回来源</p>",
                        QMessageBox::Ok, this);
        box.button(QMessageBox::Ok)->setText("知道了");
        box.exec();
    });
}

void Browser::connectActions() {
    connect(mapTab, &QPushButton::clicked, this, &Browser::homePage);
    connect(listTab, &QPushButton::clicked, this, [this] { navigate("all"); });
    connect(savedTab, &QPushButton::clicked, this, [this] { navigate("saved"); });
    connect(folderBtn, &QPushButton::clicked, this, &Browser::chooseRoot);
    connect(refreshBtn, &QPushButton::clicked, this, [this] { load(library.root, true); });
    connect(options, &QPushButton::clicked, this, &Browser::showSettings);
    connect(backButton, &QPushButton::clicked, this, &Browser::back);
    connect(grid, &QPushButton::clicked, this, [this] { setList(false); });
    connect(list, &QPushButton::clicked, this, [this] { setList(true); });
    connect(allResults, &QPushButton::clicked, this, [this] { navigate("all", true); });
    connect(order, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        query.order = SortOrder(index);
        updateResults();
    });
    connect(side, &QListWidget::currentRowChanged, this, [this](int) {
        const auto key = side->scope();
        if (!key.isEmpty() && key != query.scope)
            navigate(key, true);
    });
    debounce.setInterval(95);
    debounce.setSingleShot(true);
    connect(&debounce, &QTimer::timeout, this, [this] { updateResults(); });
    connect(search, &QLineEdit::textChanged, this, &Browser::searchEdited);
    connect(search, &QLineEdit::returnPressed, this, [this] {
        if (pages->currentWidget() == home)
            navigate("all");
        if (debounce.isActive())
            updateResults();
        if (results->items->rowCount())
            openNote(results->items->id(0));
    });
    map->navigate = [this](QString scope) { navigate(scope); };
    map->chooseFolder = [this] { chooseRoot(); };
    map->motionChanged = [this](bool on) {
        if (!unattended)
            settings.setValue("motion", on);
    };
    shelf->resume = [this](int id) {
        navigate(state.recent.contains(library.notes.at(id).rel) ? "recent" : "all", false,
                 state.recent.isEmpty() ? SortOrder::Updated : SortOrder::Smart);
        openNote(id);
    };
    shelf->more = [this](QString scope) {
        navigate(scope, false, scope == "all" ? SortOrder::Updated : SortOrder::Smart);
    };
    results->preview = [this](int id) { openNote(id); };
    results->open = reader->openFile = [this](int id) { openNative(id, false); };
    reader->openObsidian = [this](int id) { openNative(id, true); };
    results->favorite = reader->favorite = [this](int id) { toggleSaved(id); };
    results->menu = [this](int id) { noteMenu(id); };
    reader->dismiss = [this] { closeNote(); };
    reader->toggleFocus = [this] { toggleFocus(); };
    reader->back = [this] { back(); };
    reader->follow = [this](int id, QString anchor) { openNote(id, true, anchor); };
    reader->step = [this](int delta) { results->step(delta); };
    reader->status = [this](QString message) { notify(message); };
    connect(&watcher, &QFutureWatcher<Library>::finished, this, &Browser::finishLoad);
}

void Browser::registerKeys() {
    auto shortcut = [this](QString keys, std::function<void()> fn) {
        auto *key = new QShortcut(QKeySequence(keys), this);
        connect(key, &QShortcut::activated, this, std::move(fn));
    };
    shortcut("Ctrl+1", [this] { homePage(); });
    shortcut("Ctrl+2", [this] { navigate("all"); });
    shortcut("Ctrl+3", [this] { navigate("saved"); });
    shortcut("Ctrl+K", [this] {
        search->setFocus();
        search->selectAll();
    });
    shortcut("Ctrl+F", [this] {
        if (reader->current() >= 0)
            reader->beginFind();
        else {
            search->setFocus();
            search->selectAll();
        }
    });
    shortcut("Ctrl+D", [this] { toggleSaved(noteUnderCursor()); });
    shortcut("F5", [this] {
        if (refreshBtn->isEnabled())
            refreshBtn->click();
    });
    shortcut("F11", [this] { toggleFocus(); });
    shortcut("Alt+Left", [this] { back(); });
    shortcut("Alt+Up", [this] {
        if (reader->current() >= 0)
            results->step(-1);
    });
    shortcut("Alt+Down", [this] {
        if (reader->current() >= 0)
            results->step(1);
    });
    shortcut("Esc", [this] {
        if (reader->closeFind())
            return;
        if (focusing) {
            toggleFocus();
            return;
        }
        back();
    });
}

void Browser::start() {
    load(firstRoot, false);
}
void Browser::chooseRoot() {
    if (loading || ai->busy)
        return;
    const auto dir = QFileDialog::getExistingDirectory(this, "选择笔记库", library.root);
    if (dir.isEmpty())
        return;
    if (QFileInfo(dir).isRoot()) {
        notify("请选择具体的笔记文件夹");
        return;
    }
    load(QDir::cleanPath(dir), false);
}
void Browser::load(const QString &root, bool classifyAfter) {
    if (loading || ai->busy)
        return;
    loading = true;
    pendingAi = classifyAfter;
    indexWatch.start();
    updateBusy();
    if (!hadIndex)
        map->setLoading(true);
    else
        notify("正在更新本地索引…", 20000);
    const Library previous = library;
    const auto cache = root.isEmpty() ? QHash<QString, AiEntry>() : loadAiCache(aiCachePath(root));
    watcher.setFuture(
        QtConcurrent::run([root, cache, previous] { return Library::scan(root, cache, previous); }));
}

void Browser::finishLoad() {
    auto next = watcher.result();
    indexTime = int(indexWatch.elapsed());
    const bool first = !hadIndex;
    loading = false;
    hadIndex = true;
    tip->hide();
    tipTimer.stop();
    if (!next.error.isEmpty()) {
        if (first)
            map->setLoading(false);
        notify(next.error);
        updateBusy();
        if (doneAi) {
            auto done = std::move(doneAi);
            doneAi = {};
            done("ERROR " + next.error);
        }
        if (first && ready)
            ready();
        return;
    }
    if (!first && !unattended && next.root != library.root)
        settings.setValue("root", next.root);
    ai->config = loadAiConfig(aiCfgPath(next.root));
    ai->cache = loadAiCache(aiCachePath(next.root));
    applyLibrary(std::move(next));
    updateBusy();
    if (pendingAi)
        classifyPending();
    else if (!first || library.skipped)
        notify(library.skipped
                   ? QString("已加载 %1 篇，跳过 %2 个无法读取的文件").arg(noteCount()).arg(library.skipped)
                   : QString("已更新 %1 篇笔记").arg(noteCount()));
    if (first && ready)
        ready();
}

void Browser::applyLibrary(Library next) {
    const bool same = !library.root.isEmpty() && library.root == next.root;
    const int old = reader->current();
    const QString selected = old >= 0 ? library.notes.at(old).rel : QString();
    savePosition();
    if (same)
        storeAnchor();
    else {
        if (!unattended)
            state.save();
        state.restore(next.root);
        query = Query();
        trail.clear();
        anchorPath.clear();
        fromHomeSearch = false;
        if (!library.root.isEmpty()) {
            QSignalBlocker guard(search);
            search->clear();
            pages->setCurrentWidget(home);
            map->resetView();
        }
    }
    const int restored = same && old >= 0 ? next.index(selected) : -1;
    const bool kept = reader->retainIfUnchanged(next, restored);
    if (!kept) {
        reader->reset();
        reader->hide();
        results->setPreviewId(-1);
    }
    if (!state.assigned.isEmpty())
        next.categorize(ai->cache, state.assigned);
    library = std::move(next);
    if (kept)
        results->setPreviewId(restored);
    map->bind(library);
    shelf->setNotes(library, state);
    side->rebuild(library, state, query.scope);
    query.scope = side->scope();
    if (pages->currentWidget() == home)
        focusing = false;
    updateTabs();
    updateResults();
    if (same && !selected.isEmpty() && !kept) {
        if (restored >= 0)
            openNote(restored, false, {}, state.positions.value(selected));
        else {
            focusing = false;
            notify("当前笔记已移动或删除");
        }
    }
    adjustLayout();
    if (same)
        restoreAnchor();
}
void Browser::updateBusy() {
    const bool busy = loading || ai->busy;
    folderBtn->setEnabled(!busy);
    refreshBtn->setEnabled(!busy && !library.root.isEmpty());
    aiAction->setEnabled(!busy && !library.root.isEmpty());
    rootAction->setEnabled(!library.root.isEmpty());
    refreshBtn->setAccessibleName(ai->config.valid() ? "刷新并进行 AI 归类" : "刷新本地笔记");
    refreshBtn->setToolTip(ai->busy             ? "AI 正在归类，可继续浏览"
                           : loading            ? "正在扫描笔记"
                           : ai->config.valid() ? "刷新并将变更笔记的摘要交给 AI 归类  ·  F5"
                                                : "刷新本地笔记  ·  F5");
    folderBtn->setToolTip(library.root.isEmpty() ? "选择笔记目录"
                                                 : "切换笔记目录\n" + QDir::toNativeSeparators(library.root));
    aiAction->setText(ai->config.valid() ? "AI 归类设置    ·    已启用" : "AI 归类设置");
    if (!hadIndex) {
        listTab->setEnabled(!busy);
        savedTab->setEnabled(!busy);
        search->setEnabled(!busy);
    } else {
        listTab->setEnabled(true);
        savedTab->setEnabled(true);
        search->setEnabled(true);
    }
}

void Browser::classifyPending() {
    const auto pending = ai->pending(library, state);
    auto finish = [this](QString message, QString report) {
        ai->busy = false;
        updateBusy();
        notify(message, 4300);
        if (doneAi) {
            auto done = std::move(doneAi);
            doneAi = {};
            done(report);
        }
    };
    if (!ai->config.valid() || pending.isEmpty()) {
        QString report =
            !ai->config.valid()
                ? QString("AI_DISABLED_OR_INCOMPLETE config_valid=0 notes=%1 pending=%2")
                      .arg(noteCount())
                      .arg(pending.size())
                : QString("NO_NEW_NOTES notes=%1 cached=%2").arg(noteCount()).arg(ai->cache.size());
        finish(library.skipped ? QString("已载入 %1 篇，跳过 %2 个文件").arg(noteCount()).arg(library.skipped)
                               : QString("笔记库已更新，共 %1 篇").arg(noteCount()),
               report);
        return;
    }
    ai->busy = true;
    updateBusy();
    notify(QString("正在后台归类 %1 篇笔记，你可以继续阅读").arg(pending.size()));
    // Folder changes are disabled during classification. Verify timestamps again
    // at completion so an edited file never inherits its previous classification.
    ai->client.run(ai->config, pending, [this, pending, finish](QHash<int, QString> cats, QString error) {
        if (!error.isEmpty()) {
            finish("AI 归类未完成，继续使用本地分类。" + error, "AI_FAIL " + error);
            return;
        }
        auto cache = ai->cache;
        int applied = 0;
        for (const auto &it : pending) {
            if (!cats.contains(it.id))
                continue;
            const auto &note = library.notes.at(it.id);
            if (state.assigned.contains(note.rel))
                continue;
            const QFileInfo file(QDir(library.root).filePath(it.rel));
            if (!file.isFile() || file.lastModified().toMSecsSinceEpoch() != note.modified ||
                note.size != file.size())
                continue;
            cache.insert(it.rel, AiEntry{cats.value(it.id), note.modified / 1000});
            ++applied;
        }
        if (!saveAiCache(aiCachePath(library.root), cache)) {
            finish("分类缓存写入失败，请检查目录权限", "AI_FAIL CACHE_WRITE");
            return;
        }
        ai->cache = std::move(cache);
        auto updated = library;
        updated.categorize(ai->cache);
        applyLibrary(std::move(updated));
        finish(QString("AI 已归类 %1 篇笔记").arg(applied),
               QString("AI_OK applied=%1 total=%2 notes=%3 cached=%4")
                   .arg(applied)
                   .arg(pending.size())
                   .arg(noteCount())
                   .arg(ai->cache.size()));
    });
}
void Browser::refreshWithAi(std::function<void(QString)> done) {
    if (library.root.isEmpty()) {
        done("ERROR no library");
        return;
    }
    doneAi = std::move(done);
    load(library.root, true);
}
QString Browser::aiState() const {
    return QString("enabled=%1 valid=%2 cached=%3 pending=%4 promptBytes=%5 ssl=%6")
        .arg(ai->config.enabled ? 1 : 0)
        .arg(ai->config.valid() ? 1 : 0)
        .arg(ai->cache.size())
        .arg(ai->pending(library, state).size())
        .arg(qstrlen(AI_SYSTEM_PROMPT))
        .arg(QSslSocket::supportsSsl() ? 1 : 0);
}
void Browser::shotAiSettings(const QString &path) {
    auto *dlg = new AiSettingsDialog(ai->config, &ai->client, this);
    dlg->setAttribute(Qt::WA_DontShowOnScreen);
    dlg->show();
    QTimer::singleShot(220, dlg, [dlg, path] {
        dlg->grab().save(path);
        dlg->deleteLater();
    });
}
void Browser::showSettings() {
    motionAction->setChecked(!map->paused());
    settingsMenu->popup(
        options->mapToGlobal({options->width() - settingsMenu->sizeHint().width(), options->height() + 5}));
}
void Browser::openAiSettings() {
    if (loading || ai->busy || library.root.isEmpty())
        return;
    AiSettingsDialog dialog(ai->config, &ai->client, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    auto config = dialog.config();
    if (!saveAiConfig(aiCfgPath(library.root), config)) {
        notify("未保存设置，请检查笔记目录的写入权限");
        return;
    }
    ai->config = config;
    updateBusy();
    if (dialog.clearCacheRequested()) {
        if (!saveAiCache(aiCachePath(library.root), {})) {
            notify("设置已保存，无法清空分类缓存");
            return;
        }
        ai->cache.clear();
        auto next = library;
        next.categorize(ai->cache);
        applyLibrary(std::move(next));
        notify("已清空 AI 缓存并恢复本地分类");
    } else
        notify(config.valid() ? "设置已保存，点击刷新时进行 AI 归类" : "已保存配置");
}

void Browser::notify(QString message, int duration) {
    tip->setMaximumWidth(qMax(340, width() - 100));
    tip->setText(message.left(280));
    tip->adjustSize();
    tip->move((width() - tip->width()) / 2, top->height() + 13);
    tip->raise();
    tip->show();
    tipTimer.start(duration);
}
void Browser::savePosition() {
    if (reader->current() < 0)
        return;
    auto path = library.notes.at(reader->current()).rel;
    state.positions.insert(path, reader->progress());
}
void Browser::saveSession() {
    if (unattended)
        return;
    savePosition();
    state.save();
    settings.setValue("geometryV2", saveGeometry());
    settings.setValue("readerFont", reader->pointSize());
    settings.setValue("compactList", results->compact());
    settings.setValue("motion", !map->paused());
    settings.sync();
}
void Browser::closeEvent(QCloseEvent *e) {
    saveSession();
    QWidget::closeEvent(e);
}

void Browser::updateTabs() {
    const bool stars = pages->currentWidget() == home;
    mapTab->setChecked(stars);
    listTab->setChecked(!stars && query.scope != "saved");
    savedTab->setChecked(!stars && query.scope == "saved");
    keycap->setVisible(search->text().isEmpty() && search->width() > 310);
    search->setPlaceholderText(search->width() < 315           ? "搜索笔记"
                               : stars || query.scope == "all" ? "搜索标题、正文、标签或路径"
                                                               : "搜索当前分类");
}
void Browser::homePage() {
    closeNote(false);
    debounce.stop();
    fromHomeSearch = false;
    {
        QSignalBlocker guard(search);
        search->clear();
    }
    query = Query();
    shelf->setNotes(library, state);
    pages->setCurrentWidget(home);
    map->setFocus();
    updateTabs();
}
void Browser::navigate(QString scope, bool keepSearch, SortOrder sort) {
    closeNote(false);
    debounce.stop();
    fromHomeSearch = false;
    if (!keepSearch) {
        QSignalBlocker guard(search);
        search->clear();
    }
    {
        QSignalBlocker guard(side);
        side->selectScope(scope);
    }
    query.scope = side->scope();
    query.order = sort;
    pages->setCurrentWidget(collection);
    updateTabs();
    updateResults();
    adjustLayout();
}
void Browser::searchEdited() {
    if (pages->currentWidget() == home && !search->text().trimmed().isEmpty()) {
        query = Query();
        {
            QSignalBlocker block(side);
            side->selectScope("all");
        }
        pages->setCurrentWidget(collection);
        fromHomeSearch = true;
    }
    if (reader->current() >= 0)
        closeNote(false);
    if (search->text().isEmpty() && fromHomeSearch) {
        homePage();
        search->setFocus();
        return;
    }
    updateTabs();
    if (search->text().trimmed().isEmpty())
        updateResults();
    else
        debounce.start();
}
void Browser::updateResults(bool reset) {
    debounce.stop();
    query.text = search->text().trimmed();
    const bool searching = !query.text.isEmpty();
    {
        QSignalBlocker block(order);
        order->setCurrentIndex(int(query.order));
        order->setItemText(0, searching ? "相关性" : query.scope == "recent" ? "阅读顺序" : "智能排序");
    }
    results->items->apply(query);
    const int count = results->items->rowCount();
    heading->display(query, count);
    const QString name = TopicSidebar::scopeName(query.scope);
    summary->setText(searching ? QString("%1  ·  %2 个结果").arg(name).arg(count)
                               : QString("%1   ·   %2 篇").arg(name).arg(count));
    summary->setToolTip(summary->text());
    allResults->setVisible(searching && query.scope != "all");
    if (searching) {
        results->emptyText = "没有匹配的笔记";
        results->emptyTip =
            query.scope == "all" ? "试试更短的词，或按 Esc 清除搜索" : "点击「搜全部」扩大搜索范围";
    } else if (query.scope == "saved") {
        results->emptyText = "还没有收藏";
        results->emptyTip = "点笔记右上角的书签，或阅读时按 Ctrl+D";
    } else if (query.scope == "recent") {
        results->emptyText = "还没有阅读记录";
        results->emptyTip = "打开一篇笔记后，就能从这里继续阅读";
    } else {
        results->emptyText = "暂无笔记";
        results->emptyTip = "请切换目录或点击刷新";
    }
    if (reset)
        results->verticalScrollBar()->setValue(0);
    if (reader->current() >= 0)
        results->showId(reader->current(), reset);
    updateReaderActions();
    adjustLayout();
    results->viewport()->update();
}
void Browser::setList(bool dense) {
    grid->setChecked(!dense);
    list->setChecked(dense);
    results->setCompact(dense);
}
void Browser::toggleSaved(int id) {
    if (id < 0 || id >= library.notes.size())
        return;
    const auto &note = library.notes.at(id);
    const bool add = !state.favorites.remove(note.rel);
    if (add)
        state.favorites.insert(note.rel);
    if (!unattended)
        state.save();
    if (id == reader->current())
        reader->setBookmarked(add);
    if (query.scope == "saved" && !add) {
        if (reader->current() == id)
            closeNote(false);
        updateResults(false);
    } else
        results->items->changed(id);
    side->updateCounts(library, state);
    notify(add ? "已加入收藏" : "已取消收藏", 1450);
}
int Browser::noteUnderCursor() const {
    if (pages->currentWidget() != collection)
        return -1;
    if (reader->current() >= 0)
        return reader->current();
    if (results->hoverIndex() >= 0)
        return results->items->id(results->hoverIndex());
    return results->items->id(results->currentIndex().row());
}

void Browser::storeAnchor() {
    anchorPath.clear();
    auto i = results->indexAt(QPoint(15, 16));
    int id = results->items->id(i.row());
    if (id < 0)
        return;
    anchorPath = library.notes.at(id).rel;
    anchorOffset = results->visualRect(i).top();
}
void Browser::restoreAnchor() {
    if (anchorPath.isEmpty())
        return;
    const QString path = anchorPath;
    const int offset = anchorOffset;
    QTimer::singleShot(0, this, [this, path, offset] {
        if (!results->isVisible())
            return;
        const int row = results->items->rowOf(library.index(path));
        if (row < 0)
            return;
        const auto i = results->items->index(row);
        auto *scroll = results->verticalScrollBar();
        scroll->setValue(scroll->value() + results->visualRect(i).top() - offset);
    });
}

void Browser::openNote(int id, bool link, const QString &section, double where) {
    if (id < 0 || id >= library.notes.size())
        return;
    const int old = reader->current();
    if (old == id && !link && where < 0)
        return;
    savePosition();
    if (link && old >= 0) {
        trail.append({library.notes.at(old).rel, reader->progress()});
        if (trail.size() > 50)
            trail.removeFirst();
    } else if (where < 0)
        trail.clear();
    if (old < 0)
        storeAnchor();
    const auto &note = library.notes.at(id);
    state.opened(note.rel);
    if (!unattended)
        state.save();
    side->updateCounts(library, state);
    reader->show();
    if (old < 0) {
        const int available = hs->width();
        int target = qBound(395, available * 45 / 100, 720);
        if (!unattended)
            target = qBound(reader->minimumWidth(), settings.value("readerWidth", target).toInt(),
                            qMax(reader->minimumWidth(), available - 355));
        hs->setSizes({qMax(340, available - target - 7), target});
    }
    results->setPreviewId(id);
    if (where < 0)
        where = (link || !query.text.isEmpty()) ? 0 : state.positions.value(note.rel);
    reader->display(id, where, link ? QStringList() : results->items->terms, section);
    adjustLayout();
    updateReaderActions();
    if (!link)
        results->showId(id);
}
void Browser::closeNote(bool anchor) {
    if (reader->current() < 0)
        return;
    savePosition();
    if (!unattended)
        state.save();
    reader->reset();
    reader->hide();
    trail.clear();
    focusing = false;
    results->setPreviewId(-1);
    adjustLayout();
    if (anchor)
        restoreAnchor();
}
void Browser::updateReaderActions() {
    if (reader->current() < 0)
        return;
    int row = results->items->rowOf(reader->current());
    reader->setNavigation(row > 0, row >= 0 && row + 1 < results->items->rowCount(), !trail.isEmpty(),
                          focusing);
}
void Browser::back() {
    if (pages->currentWidget() == home) {
        if (search->hasFocus()) {
            map->setFocus();
            return;
        }
        navigate("all");
        return;
    }
    if (reader->current() >= 0) {
        while (!trail.isEmpty()) {
            auto old = trail.takeLast();
            const int id = library.index(old.path);
            if (id >= 0) {
                openNote(id, false, {}, old.position);
                return;
            }
        }
        closeNote();
        return;
    }
    if (!search->text().isEmpty()) {
        search->clear();
        return;
    }
    homePage();
}
void Browser::toggleFocus() {
    if (reader->current() < 0)
        return;
    focusing = !focusing;
    adjustLayout();
    updateReaderActions();
    reader->documentView()->setFocus();
}
void Browser::openNative(int id, bool obsidian) {
    if (id < 0 || id >= library.notes.size())
        return;
    const auto &n = library.notes.at(id);
    const auto file = QDir(library.root).filePath(n.rel);
    if (!QFileInfo(file).isFile()) {
        notify("文件已移动，请刷新笔记库");
        return;
    }
    QUrl url = QUrl::fromLocalFile(file);
    if (obsidian)
        url = QUrl("obsidian://open?path=" + QString::fromLatin1(QUrl::toPercentEncoding(file)));
    if (!QDesktopServices::openUrl(url))
        notify(obsidian ? "未能启动 Obsidian，请检查是否已安装" : "无法打开原文件");
}
void Browser::assignTopic(int id, const QString &key) {
    if (id < 0 || id >= library.notes.size())
        return;
    const auto rel = library.notes.at(id).rel;
    if (key.isEmpty())
        state.assigned.remove(rel);
    else
        state.assigned.insert(rel, key);
    if (!unattended)
        state.save();
    storeAnchor();
    library.categorize(ai->cache, state.assigned);
    map->bind(library);
    side->rebuild(library, state, query.scope);
    query.scope = side->scope();
    updateTabs();
    updateResults(false);
    if (reader->current() == id && results->items->rowOf(id) < 0)
        closeNote(false);
    restoreAnchor();
    notify((key.isEmpty() ? "已恢复自动分类  ·  " : "已指定主题  ·  ") +
           topics().at(library.notes.at(id).topic).shortName);
}
void Browser::noteMenu(int id) {
    if (id < 0 || id >= library.notes.size())
        return;
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto &note = library.notes.at(id);
    const QString path = note.rel;
    auto action = [this, menu, path](Art::Glyph symbol, QString text, std::function<void(int)> fn) {
        auto *item = menu->addAction(Art::icon(symbol), text);
        connect(item, &QAction::triggered, this, [this, path, fn] {
            const int i = library.index(path);
            if (i >= 0)
                fn(i);
        });
    };
    action(Art::Eye, "阅读笔记", [this](int i) { openNote(i); });
    action(Art::Bookmark, state.favorites.contains(path) ? "取消收藏" : "加入收藏",
           [this](int i) { toggleSaved(i); });
    auto *categories = menu->addMenu(Art::icon(Art::Orbit), "指定主题");
    const auto current = state.assigned.value(path);
    auto option = [this, categories, path, current](QString label, QString key) {
        auto *item = categories->addAction(label);
        item->setCheckable(true);
        item->setChecked(key == current);
        connect(item, &QAction::triggered, this,
                [this, path, key] { assignTopic(library.index(path), key); });
    };
    option("自动分类", {});
    categories->addSeparator();
    for (const auto &topic : topics())
        option(topic.name, topic.key);
    menu->addSeparator();
    action(Art::Open, "打开原文件", [this](int i) { openNative(i, false); });
    action(Art::Obsidian, "在 Obsidian 中打开", [this](int i) { openNative(i, true); });
    action(Art::Copy, "复制文件路径", [this](int i) {
        QApplication::clipboard()->setText(
            QDir::toNativeSeparators(QDir(library.root).filePath(library.notes.at(i).rel)));
        notify("已复制文件路径");
    });
    menu->popup(QCursor::pos());
}

void Browser::adjustLayout() {
    if (!pages || !reader)
        return;
    const bool reading = reader->current() >= 0;
    const bool slim = width() < 985;
    const bool hideResults = reading && (focusing || width() < 875);
    side->setVisible(!reading || (!focusing && width() >= 1230));
    resultsPanel->setVisible(!hideResults);
    heading->setFixedHeight(height() >= 710 ? 122 : 92);
    heading->setVisible(!reading && query.text.isEmpty() && height() >= 605);
    shelf->setFixedHeight(height() >= 710 ? 135 : 108);
    backButton->setVisible(!reading);
    for (auto *tab : {mapTab, listTab, savedTab}) {
        tab->setText(slim ? QString() : tab->property("caption").toString());
        tab->setFixedWidth(slim ? 43 : tab == listTab ? 100 : 84);
    }
    top->findChild<QLabel *>("wordmark")->setVisible(width() >= 900);
    search->setMaximumWidth(qBound(270, int(width() * .335), 660));
    search->setMinimumWidth(160);
    keycap->setVisible(search->text().isEmpty() && search->width() > 310);
    if (maximize)
        maximize->setIcon(Art::icon(isMaximized() ? Art::Restore : Art::Maximize));
    const bool showBack = heading->isVisible();
    backButton->setText(showBack ? " 返回星图" : "");
    backButton->setFixedWidth(showBack ? 103 : 31);
    summary->setText(showBack ? QString() : summary->toolTip());
    if (isVisible())
        updateTabs();
}
void Browser::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    adjustLayout();
}
void Browser::changeEvent(QEvent *e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange)
        adjustLayout();
}

bool Browser::nativeEvent(const QByteArray &type, void *message, long *result) {
#ifdef Q_OS_WIN
    const auto *msg = static_cast<MSG *>(message);
    if (msg->message == WM_NCHITTEST && !isMaximized() && !isFullScreen()) {
        RECT bounds;
        if (GetWindowRect(msg->hwnd, &bounds)) {
            const int x = short(LOWORD(msg->lParam)), y = short(HIWORD(msg->lParam));
            const int border = qRound(6 * devicePixelRatioF());
            const bool l = x < bounds.left + border, r = x >= bounds.right - border;
            const bool t = y < bounds.top + border, b = y >= bounds.bottom - border;
            if (l || r || t || b) {
                *result = t   ? (l   ? HTTOPLEFT
                                 : r ? HTTOPRIGHT
                                     : HTTOP)
                          : b ? (l   ? HTBOTTOMLEFT
                                 : r ? HTBOTTOMRIGHT
                                     : HTBOTTOM)
                              : (l ? HTLEFT : HTRIGHT);
                return true;
            }
        }
    }
#endif
    return QWidget::nativeEvent(type, message, result);
}
