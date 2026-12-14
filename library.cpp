#include "library.h"
#include <algorithm>

static QList<Topic> makeTopics() {
    struct Raw {
        const char *k, *n;
        bool f;
        const char *kw;
    };
    static const Raw raw[] = {
        {"rtos", "FreeRTOS / RTOS 内核", true,
         "freertos|rtos|xtaskcreate|任务控制块|tcb_t|调度器|pendsv|信号量|消息队列|优先级反转|优先级继承|"
         "阻塞态|挂起|vtaskdelay|任务状态|临界区|线程安全|二值信号量|任务创建|任务调度|队列定义|空闲任务|"
         "时间片|一个任务创建"},
        {"core", "Cortex-M3 内核 · 异常与中断", true,
         "cortex|primask|faultmask|basepri|svc|systick|异常屏蔽|中断分组|nvic|向量表|栈溢出|"
         "xportstartscheduler|prvstartfirsttask|中断优先级|hardfault|异常|内核寄存器|屏蔽寄存器"},
        {"porting", "系统移植 · RK3568 Linux 驱动", true,
         "rk3568|sdk镜像|系统移植|linux "
         "驱动|linux驱动|设备树|buildroot|uboot|镜像定制|内核移植|驱动开发|交叉编译|根文件系统|烧录"},
        {"review", "复习提纲 · 面试速查", true,
         "面试题|晨考|复习|背诵|知识点总结|速查|简答题|题目|阶段总结|易错|考点|标准答案|提纲"},
        {"stm32", "STM32 基础与片上外设", false,
         "stm32|stem32|gpio|rcc|时钟树|sram|flash|上电启动|复位|低功耗|看门狗|rtc|adc|定时器|pwm|psc|arr|ccr|"
         "最小开发板|供电|开机电路|创建项目|keil|f411|dma|编码器|旋转编码器|舵机|独立看门狗|中断函数|oled|"
         "光敏|温湿度"},
        {"proto", "通信协议与联网", false,
         "i2c|iic|spi|usart|串口|modbus|crc|rs485|rs232|ttl|http|mqtt|esp8266|wifi|蓝牙|发布订阅|qos|url|"
         "协议|应答|差分|电平|半双工|功能码"},
        {"circuit", "电路 · 元器件 · 数电模电", false,
         "pcb|数电|模电|模拟电路|电容|电感|mos管|电子元件|电路图|三极管|二极管|运算放大器|电学|元件符号"},
        {"cpp", "C++ 语言", false,
         "命名空间|内联函数|函数重载|默认参数|引用|const|继承|多态|虚函数|虚函数表|菱形继承|模板|类模板|"
         "强制类型转换|友元|构造函数|explicit|static "
         "成员|左值|右值|运算符重载|名称遮蔽|struct|拷贝构造|智能指针|using|c++"},
        {"qt", "Qt 应用开发", false,
         "信号与槽|信号和槽|connect|qwidget|qtimer|qthread|qtablewidget|布局|登录系统|qt "
         "|qt5|qt学习|事件处理|spinbox|label|自定义信号|控件|槽函数|ui->"},
        {"linux", "Linux / 系统编程基础", false,
         "sqlite|线程|互斥锁|条件变量|生产者|消费者|socket|网络编程|git|枚举|c语言操作|管道|进程"},
    };
    QList<Topic> out;
    for (const Raw &r : raw) {
        Topic t;
        t.key = r.k;
        t.name = r.n;
        t.focus = r.f;
        t.kw = QString::fromUtf8(r.kw).split('|', QString::SkipEmptyParts);
        out << t;
    }
    Topic misc;
    misc.key = "misc";
    misc.name = "碎片 / 待整理";
    misc.focus = false;
    out << misc;
    const QStringList labels = {"FreeRTOS 内核", "Cortex-M3 中断", "RK3568 系统移植", "复习与面试",
                                "STM32 外设",    "通信协议",       "电路与元器件",    "C++ 语言",
                                "Qt 应用开发",   "Linux 编程",     "待整理"};
    Q_ASSERT(labels.size() == out.size());
    for (int i = 0; i < out.size(); ++i)
        out[i].shortName = labels.at(i);
    return out;
}

static const QSet<QString> SKIP_DIRS = {".obsidian",       "_笔记工具",    ".git",
                                        ".workbuddy",      "node_modules", "resources",
                                        "笔记一览-桌面版", "NotesBrowser"};

const QList<Topic> &topics() {
    static const auto all = makeTopics();
    return all;
}
int topicIndex(const QString &key) {
    for (int i = 0; i < topics().size(); ++i)
        if (topics().at(i).key == key)
            return i;
    return topics().size() - 1;
}
QString stripFront(const QString &md) {
    if (!md.startsWith("---"))
        return md;
    static const QRegularExpression re("^---\\r?\\n[\\s\\S]*?\\r?\\n---\\r?\\n");
    QString s = md;
    return s.remove(re);
}
static QString plainText(const QString &md) {
    QString s = stripFront(md);
    s.replace(QRegularExpression("!\\[\\[[^\\]]*\\]\\]"), " ");
    s.replace(QRegularExpression("!\\[[^\\]]*\\]\\([^)]*\\)"), " ");
    s.replace(QRegularExpression("\\[\\[([^\\]|]+)(?:\\|[^\\]]*)?\\]\\]"), "\\1");
    s.replace(QRegularExpression("\\[([^\\]]+)\\]\\([^)]*\\)"), "\\1");
    s.replace(QRegularExpression("```[a-zA-Z0-9_+]*"), " ");
    s.replace(QRegularExpression("^\\s{0,3}#{1,6}\\s*", QRegularExpression::MultilineOption), "");
    s.replace(QRegularExpression("[-=]{4,}"), " ");
    s.replace(QRegularExpression("[`*>|]"), " ");
    s.replace(QRegularExpression("\\s+"), " ");
    return s.trimmed();
}
static QStringList headList(const QString &md) {
    QStringList hs;
    static const QRegularExpression re("^\\s{0,3}#{1,6}\\s+(.+)$", QRegularExpression::MultilineOption);
    auto it = re.globalMatch(md);
    while (it.hasNext())
        hs << it.next().captured(1).trimmed();
    return hs;
}
static QString classify(const QString &title, const QString &text, const QString &rel,
                        const QList<Topic> &ts) {
    QString lt = title.toLower(), lx = text.left(5000).toLower();
    QHash<QString, double> sc;
    for (const Topic &t : ts)
        sc.insert(t.key, 0.0);
    for (const Topic &t : ts) {
        for (const QString &k : t.kw) {
            QString kl = k.toLower();
            if (lt.contains(kl))
                sc[t.key] += 4.0;
            sc[t.key] += qMin(lx.count(kl), 6) * 0.7;
        }
    }
    QString d = rel.contains('/') ? rel.section('/', 0, 0).toLower() : "";
    if (d.startsWith("day1") || d.startsWith("day20"))
        sc["linux"] += 3.0;
    if (QRegularExpression("^day2[1-8]").match(d).hasMatch())
        sc["cpp"] += 3.0;
    if (QRegularExpression("^day(29|3[0-5])").match(d).hasMatch())
        sc["qt"] += 3.0;
    if (d.startsWith("day36"))
        sc["circuit"] += 3.0;
    if (QRegularExpression("^day4[2-3]").match(d).hasMatch())
        sc["proto"] += 3.0;
    if (QRegularExpression("^day(3[7-9]|40)").match(d).hasMatch())
        sc["stm32"] += 1.5;

    QString best = "misc";
    double bs = -1;
    for (const Topic &t : ts)
        if (sc[t.key] > bs) {
            bs = sc[t.key];
            best = t.key;
        }
    if (bs < 2.6)
        return "misc";
    return best;
}
static int importance(qint64 size, int ageDays, const QString &title, int heads, bool focus, int nimg) {
    static const QRegularExpression hot("总结|详解|深度解析|彻底剖析|复习|面试|晨考|背诵|知识点|速查|题目|"
                                        "机制|流程|原理|区别|问题|笔记|提纲|实战");
    int s = 0;
    if (ageDays <= 14)
        s += 45;
    else if (ageDays <= 45)
        s += 22;
    else if (ageDays <= 90)
        s += 8;
    if (size >= 4000)
        s += 28;
    else if (size >= 1500)
        s += 16;
    else if (size >= 600)
        s += 8;
    else if (size >= 200)
        s += 2;
    else
        s -= 25;
    if (hot.match(title).hasMatch())
        s += 18;
    if (heads >= 4)
        s += 10;
    else if (heads >= 2)
        s += 5;
    if (focus)
        s += 20;
    if (nimg >= 3)
        s += 3;
    return s;
}

QString detectRoot(const QString &appDir) {
    auto usable = [](const QString &dir) {
        QFileInfo fi(dir);
        return !dir.isEmpty() && fi.isDir() && !fi.isRoot();
    };
    QSettings settings("NotesBrowser", "NotesBrowser");
    const QString saved = settings.value("root").toString();
    // A directory chosen in the app must survive restart even if the portable
    // distribution ships with an initial notes-root.txt.
    if (usable(saved))
        return QDir(saved).absolutePath();
    QFile cf(appDir + "/notes-root.txt");
    if (cf.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString path = QString::fromUtf8(cf.readLine()).trimmed();
        if (!path.isEmpty()) {
            path = QDir(appDir).absoluteFilePath(path);
            if (usable(path))
                return QDir::cleanPath(path);
        }
    }
    QDir dir(appDir);
    for (int i = 0; i < 4 && !dir.isRoot(); ++i) {
        if (QFileInfo(dir.filePath(".obsidian")).isDir())
            return dir.absolutePath();
        if (!dir.cdUp())
            break;
    }
    return {};
}

static Note readNote(const QFileInfo &file, const QString &rel, QString raw) {
    Note n;
    n.rel = rel;
    n.modified = file.lastModified().toMSecsSinceEpoch();
    n.size = file.size();
    n.raw = std::move(raw);
    const QString stem = file.completeBaseName();
    const auto heads = n.markdown() ? headList(n.raw) : QStringList();
    n.headingCount = heads.size();
    n.text = n.markdown() ? plainText(n.raw) : n.raw.simplified();
    static const QRegularExpression unnamed("^(\\d+|[a-zA-Z]|未命名|测试|图|新建|无标题|todo|草稿|临时)\\s*$",
                                            QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression review(
        "复习|晨考|面试|背诵|速查|简答题|标准答案|题目|知识点总结|阶段总结|练习|考点|提纲|错题");
    n.title = stem;
    if (unnamed.match(stem).hasMatch()) {
        if (!heads.isEmpty())
            n.title = heads.first().left(80);
        else if (n.markdown() && n.text.size() > 3)
            n.title = n.text.left(32).trimmed();
    }
    if (n.title.isEmpty())
        n.title = rel;
    n.localTopic = topicIndex(n.size >= 150 && review.match(n.title).hasMatch()
                                  ? QString("review")
                                  : classify(n.title, n.text, rel, topics()));
    n.summary = n.text;
    if (n.summary.startsWith(n.title, Qt::CaseInsensitive))
        n.summary = n.summary.mid(n.title.size()).trimmed();
    n.summary = n.summary.left(240);
    if (n.summary.isEmpty())
        n.summary = n.text.isEmpty() ? n.rel : n.text.left(240);

    // Preserve author tags before inferred keywords. Never invent a tag on an empty note.
    if (n.markdown()) {
        // A preprocessor directive in a fenced C++ example is not a note tag.
        static const QSet<QString> cpp = {"include", "define", "endif", "ifdef", "ifndef",  "pragma", "if",
                                          "else",    "elif",   "undef", "error", "warning", "line"};
        static const QRegularExpression tags(R"((?:^|\s)#([\p{L}\p{N}_/-]+))");
        auto matches = tags.globalMatch(n.raw);
        while (matches.hasNext() && n.tags.size() < 12) {
            const auto tag = matches.next().captured(1);
            if (!cpp.contains(tag) && !n.tags.contains(tag, Qt::CaseInsensitive))
                n.tags << tag;
        }
    }
    const QString sample = n.text.left(3000).toCaseFolded();
    for (const auto &word : topics().at(n.localTopic).kw) {
        if (n.tags.size() >= 4)
            break;
        if (sample.contains(word) && !n.tags.contains(word.trimmed(), Qt::CaseInsensitive))
            n.tags << word.trimmed();
    }
    return n;
}

Library Library::scan(const QString &path, const QHash<QString, AiEntry> &cache, const Library &previous) {
    Library lib;
    lib.root = path;
    lib.counts.fill(0, topics().size());
    if (path.isEmpty() || !QFileInfo(path).isDir() || QFileInfo(path).isRoot() ||
        !QFileInfo(path).isReadable()) {
        lib.error = "请先选择可以读取的笔记文件夹";
        return lib;
    }
    static const QSet<QString> pictures = {"png", "jpg", "jpeg", "gif", "bmp", "webp"};
    const QDir rootDir(path);
    QStringList dirs = {path};
    const bool reuse = (previous.root == path);
    while (!dirs.isEmpty()) {
        const QString folder = dirs.takeLast();
        const auto entries =
            QDir(folder).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                                       QDir::Name | QDir::IgnoreCase);
        for (const auto &fi : entries) {
            if (fi.isDir()) {
                if (!SKIP_DIRS.contains(fi.fileName()))
                    dirs.append(fi.absoluteFilePath());
                continue;
            }
            const QString ext = fi.suffix().toLower();
            const QString rel = rootDir.relativeFilePath(fi.absoluteFilePath());
            if (pictures.contains(ext)) {
                lib.images.insert(rel);
                lib.imagesByName[fi.fileName().toCaseFolded()] << rel;
                continue;
            }
            if ((ext != "md" && ext != "txt" && ext != "cpp") || fi.fileName().startsWith("📖"))
                continue;
            const int old = reuse ? previous.index(rel) : -1;
            if (old >= 0 && previous.notes[old].size == fi.size() &&
                previous.notes[old].modified == fi.lastModified().toMSecsSinceEpoch() &&
                previous.notes[old].rel == rel) {
                lib.notes.append(previous.notes[old]);
                ++lib.reused;
            } else {
                QFile file(fi.absoluteFilePath());
                if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    ++lib.skipped;
                    continue;
                }
                QTextStream in(&file);
                in.setCodec("UTF-8");
                auto raw = in.readAll();
                if (file.error() != QFileDevice::NoError) {
                    ++lib.skipped;
                    continue;
                }
                lib.notes.append(readNote(fi, rel, std::move(raw)));
            }
            const int id = lib.notes.size() - 1;
            lib.byPath.insert(rel.toCaseFolded(), id);
            lib.byStem[fi.completeBaseName().toCaseFolded()].append(id);
        }
    }
    lib.categorize(cache);
    return lib;
}

void Library::categorize(const QHash<QString, AiEntry> &cache, const QHash<QString, QString> &assigned) {
    counts.fill(0, topics().size());
    stars = 0;
    QVector<int> candidates;
    const auto today = QDate::currentDate();
    for (int i = 0; i < notes.size(); ++i) {
        auto &n = notes[i];
        auto it = cache.constFind(n.rel);
        n.topic =
            it != cache.constEnd() && it->mtime == n.modified / 1000 ? topicIndex(it->cat) : n.localTopic;
        const auto chosen = assigned.constFind(n.rel);
        if (chosen != assigned.constEnd())
            n.topic = topicIndex(chosen.value());
        ++counts[n.topic];
        const int age = int(QDateTime::fromMSecsSinceEpoch(n.modified).date().daysTo(today));
        n.score =
            importance(n.size, age, n.title, n.headingCount, topics().at(n.topic).focus, n.raw.count("![["));
        n.star = false;
        if (n.size >= 500)
            candidates.append(i);
    }
    std::sort(candidates.begin(), candidates.end(), [&](int a, int b) {
        const auto &x = notes.at(a), &y = notes.at(b);
        if (x.score != y.score)
            return x.score > y.score;
        if (x.modified != y.modified)
            return x.modified > y.modified;
        return x.rel < y.rel;
    });
    stars = qMin(14, candidates.size());
    for (int i = 0; i < stars; ++i)
        notes[candidates[i]].star = true;
}

static QStringList linkPaths(const Note &source, const QString &name) {
    QString path = QDir::fromNativeSeparators(name.trimmed());
    const bool fromRoot = path.startsWith('/');
    if (fromRoot)
        path.remove(0, 1);
    QStringList paths;
    if (!fromRoot)
        paths << QDir::cleanPath(QFileInfo(source.rel).path() + "/" + path);
    paths << QDir::cleanPath(path);
    return paths;
}

int Library::resolveNote(int from, const QString &path) const {
    if (from < 0 || from >= notes.size())
        return -1;
    if (path.isEmpty())
        return from;
    for (const auto &candidate : linkPaths(notes[from], path)) {
        int i = index(candidate);
        if (i < 0)
            i = index(candidate + ".md");
        if (i >= 0)
            return i;
    }
    if (path.contains('/'))
        return -1;
    QString stem = path.toCaseFolded();
    if (stem.endsWith(".md"))
        stem.chop(3);
    auto ids = byStem.value(stem);
    return ids.size() == 1 ? ids.first() : -1;
}

QString Library::resolveImage(int from, const QString &path) const {
    if (from < 0 || from >= notes.size() || path.isEmpty())
        return {};
    QStringList names = imagesByName.value(QFileInfo(path).fileName().toCaseFolded());
    for (const auto &candidate : linkPaths(notes[from], path)) {
        if (images.contains(candidate))
            return QDir(root).filePath(candidate);
        for (const auto &rel : names)
            if (!candidate.compare(rel, Qt::CaseInsensitive))
                return QDir(root).filePath(rel);
    }
    return names.size() == 1 && !path.contains('/') ? QDir(root).filePath(names.first()) : QString();
}

void ReadingState::restore(const QString &root) {
    group.clear();
    recent.clear();
    favorites.clear();
    positions.clear();
    assigned.clear();
    if (root.isEmpty())
        return;
    auto key = QDir::cleanPath(root).toCaseFolded().toUtf8();
    group =
        "vaults/" + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
    QSettings st(QSettings::defaultFormat(), QSettings::UserScope, "NotesBrowser", "NotesBrowser");
    st.beginGroup(group);
    const auto paths = st.value("favorites").toStringList();
    for (const auto &path : paths)
        favorites.insert(path);
    recent = st.value("recent").toStringList();
    const auto manual = st.value("topics").toMap();
    for (auto it = manual.constBegin(); it != manual.constEnd(); ++it) {
        const auto key = it.value().toString();
        if (topics().at(topicIndex(key)).key == key)
            assigned.insert(it.key(), key);
    }
    const auto progress = st.value("progress").toMap();
    for (auto it = progress.begin(); it != progress.end(); ++it)
        positions.insert(it.key(), qBound(0., it.value().toDouble(), 1.));
}

void ReadingState::save() const {
    if (group.isEmpty())
        return;
    QSettings st(QSettings::defaultFormat(), QSettings::UserScope, "NotesBrowser", "NotesBrowser");
    st.beginGroup(group);
    st.setValue("favorites", QStringList(favorites.values()));
    st.setValue("recent", recent);
    QVariantMap items;
    for (const auto &path : recent)
        if (positions.contains(path))
            items[path] = positions.value(path);
    st.setValue("progress", items);
    QVariantMap manual;
    for (auto it = assigned.constBegin(); it != assigned.constEnd(); ++it)
        manual[it.key()] = it.value();
    st.setValue("topics", manual);
}

void ReadingState::opened(const QString &rel) {
    recent.removeAll(rel);
    recent.prepend(rel);
    while (recent.size() > 60)
        positions.remove(recent.takeLast());
}

QStringList queryTerms(const QString &text) {
    QStringList terms;
    static const QRegularExpression token(R"rx("([^"]+)"|(\S+))rx");
    auto it = token.globalMatch(text);
    while (it.hasNext()) {
        auto match = it.next();
        QString word = match.captured(1).isEmpty() ? match.captured(2) : match.captured(1);
        if (!terms.contains(word, Qt::CaseInsensitive))
            terms << word;
    }
    return terms;
}

static int matchNote(const Note &n, const QStringList &terms, QString &excerpt) {
    int score = 0;
    for (const auto &term : terms) {
        if (!n.title.compare(term, Qt::CaseInsensitive))
            score += 150;
        else if (n.title.startsWith(term, Qt::CaseInsensitive))
            score += 95;
        else if (n.title.contains(term, Qt::CaseInsensitive))
            score += 75;
        else if (n.tags.contains(term, Qt::CaseInsensitive))
            score += 36;
        else if (n.rel.contains(term, Qt::CaseInsensitive))
            score += 28;
        else {
            const QString *body = &n.text;
            int pos = n.text.indexOf(term, 0, Qt::CaseInsensitive);
            if (pos < 0) {
                body = &n.raw;
                pos = n.raw.indexOf(term, 0, Qt::CaseInsensitive);
            }
            if (pos < 0)
                return -1;
            score += pos < 180 ? 20 : 10;
            if (excerpt.isEmpty() && !n.summary.left(46).contains(term, Qt::CaseInsensitive)) {
                const int start = qMax(0, pos - 12);
                excerpt = (start ? "…" : "") + body->mid(start, 180).simplified();
            }
        }
    }
    return score;
}

QVector<Result> searchNotes(const Library &lib, const ReadingState &state, const Query &query) {
    QVector<Result> results;
    const auto terms = queryTerms(query.text);
    const auto &scope = query.scope;
    const bool recent = scope == "recent";
    auto add = [&](int id) {
        if (id < 0)
            return;
        const auto &n = lib.notes.at(id);
        if (scope == "saved" && !state.favorites.contains(n.rel))
            return;
        if (scope == "stars" && !n.star)
            return;
        if (!recent && scope != "all" && scope != "saved" && scope != "stars" &&
            scope != topics().at(n.topic).key)
            return;
        Result result;
        result.id = id;
        result.rank = matchNote(n, terms, result.excerpt);
        if (result.rank >= 0)
            results.append(result);
    };
    if (recent)
        for (const auto &path : state.recent)
            add(lib.index(path));
    else
        for (int id = 0; id < lib.notes.size(); ++id)
            add(id);
    if (recent && terms.isEmpty() && query.order == SortOrder::Smart)
        return results;
    std::stable_sort(results.begin(), results.end(), [&](const Result &a, const Result &b) {
        const auto &x = lib.notes.at(a.id), &y = lib.notes.at(b.id);
        if (query.order == SortOrder::Title) {
            int cmp = QString::compare(x.title, y.title, Qt::CaseInsensitive);
            if (cmp)
                return cmp < 0;
        }
        if (query.order == SortOrder::Smart) {
            if (a.rank != b.rank)
                return a.rank > b.rank;
            if (recent)
                return false;
            if (x.star != y.star)
                return x.star;
            if (x.star && x.score != y.score)
                return x.score > y.score;
        }
        if (x.modified != y.modified)
            return x.modified > y.modified;
        return x.rel < y.rel;
    });
    return results;
}
