#include "reader.h"
#include <algorithm>
#include <cmath>

namespace {
// Only resources registered by the current note are eligible for automatic loading.
// A Markdown URL never fetches remote content or opens an unrelated local file.
class LocalDocument final : public QTextDocument {
public:
    using QTextDocument::QTextDocument;

protected:
    QVariant loadResource(int type, const QUrl &) override {
        if (type == QTextDocument::ImageResource) {
            QImage blank(1, 1, QImage::Format_ARGB32);
            blank.fill(Qt::transparent);
            return blank;
        }
        return {};
    }
};
// QTextBrowser does not own custom documents via its private text control.
// Dispose on the next event loop turn in case we are handling a link from it.
void replaceDocument(QTextBrowser *view, LocalDocument *next) {
    QPointer<QTextDocument> previous = view->document();
    view->setExtraSelections({});
    view->setDocument(next);
    if (previous && previous->parent() == view)
        previous->deleteLater();
}
class ImageCanvas final : public QGraphicsView {
public:
    explicit ImageCanvas(const QImage &image) {
        setScene(new QGraphicsScene(this));
        scene()->addPixmap(QPixmap::fromImage(image))->setTransformationMode(Qt::SmoothTransformation);
        setDragMode(ScrollHandDrag);
        setTransformationAnchor(AnchorUnderMouse);
        setResizeAnchor(AnchorViewCenter);
        setFrameShape(QFrame::NoFrame);
        setBackgroundBrush(QColor("#080d1b"));
        setAccessibleName("图片预览，滚轮缩放，拖动平移");
    }
    void fit() {
        fitInView(scene()->sceneRect(), Qt::KeepAspectRatio);
        if (transform().m11() > 1)
            resetTransform();
    }
    void zoom(double ratio) {
        const auto old = transform().m11();
        const auto target = qBound(.025, old * ratio, 8.);
        scale(target / old, target / old);
    }

protected:
    void wheelEvent(QWheelEvent *e) override {
        zoom(std::pow(1.18, e->angleDelta().y() / 120.));
        e->accept();
    }
};

void showPicture(QWidget *owner, const QImage &image, QString title) {
    auto *dialog = new QDialog(owner, Qt::Dialog | Qt::FramelessWindowHint);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    dialog->setObjectName("pictureViewer");
    dialog->resize(owner->window()->size() - QSize(50, 50));
    auto *layout = new QVBoxLayout(dialog);
    auto *bar = new QHBoxLayout;
    auto *label = new QLabel(title);
    label->setTextFormat(Qt::PlainText);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    bar->addWidget(label, 1);
    auto *out = Art::tool(Art::ZoomOut, "缩小");
    auto *fit = Art::tool(Art::Target, "适合窗口");
    auto *in = Art::tool(Art::ZoomIn, "放大");
    auto *close = Art::tool(Art::Close, "关闭图片  ·  Esc");
    for (auto *button : {out, fit, in, close})
        bar->addWidget(button);
    layout->addLayout(bar);
    auto *canvas = new ImageCanvas(image);
    layout->addWidget(canvas, 1);
    QObject::connect(close, &QPushButton::clicked, dialog, &QDialog::reject);
    QObject::connect(fit, &QPushButton::clicked, canvas, &ImageCanvas::fit);
    QObject::connect(out, &QPushButton::clicked, canvas, [canvas] { canvas->zoom(.8); });
    QObject::connect(in, &QPushButton::clicked, canvas, [canvas] { canvas->zoom(1.25); });
    dialog->show();
    canvas->fit();
    canvas->setFocus();
}

QString escaped(QString text) {
    return text.replace("\\", "\\\\")
        .replace("[", "\\[")
        .replace("]", "\\]")
        .replace("*", "\\*")
        .replace("_", "\\_");
}
QString anchorKey(QString input) {
    input = input.trimmed().toCaseFolded();
    return input.replace(' ', '-');
}
} // namespace
Reader::Reader(const Library &library, const ReadingState &state) : lib(library), reading(state) {
    setObjectName("reader");
    setMinimumWidth(332);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(15, 12, 15, 12);
    outer->setSpacing(9);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(2);
    backBtn = Art::tool(Art::Back, "返回双链来源  ·  Alt+左键", 29);
    prevBtn = Art::tool(Art::Up, "上一篇  ·  Alt+↑", 29);
    nextBtn = Art::tool(Art::Down, "下一篇  ·  Alt+↓", 29);
    starBtn = Art::tool(Art::Bookmark, "收藏  ·  Ctrl+D", 29);
    outlineBtn = Art::tool(Art::Rows, "文章目录", 29);
    auto *findButton = Art::tool(Art::Search, "在文中查找  ·  Ctrl+F", 29);
    auto *typeButton = Art::tool(Art::Text, "正文字号", 29);
    focusBtn = Art::tool(Art::Expand, "专注阅读  ·  F11", 29);
    dismissBtn = Art::tool(Art::Close, "关闭阅读  ·  Esc", 29);
    actions->addWidget(backBtn);
    actions->addWidget(prevBtn);
    actions->addWidget(nextBtn);
    actions->addStretch();
    for (auto *button : {outlineBtn, findButton, typeButton, starBtn, focusBtn, dismissBtn})
        actions->addWidget(button);
    outer->addLayout(actions);
    meter = new QProgressBar;
    meter->setRange(0, 1000);
    meter->setFixedHeight(2);
    meter->setTextVisible(false);
    outer->addWidget(meter);
    name = new QLabel;
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    name->setObjectName("readerTitle");
    name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    name->setMaximumHeight(86);
    outer->addWidget(name);
    location = new QLabel;
    location->setTextFormat(Qt::PlainText);
    location->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    location->setObjectName("muted");
    outer->addWidget(location);
    findBox = new QWidget;
    auto *finder = new QHBoxLayout(findBox);
    finder->setContentsMargins(0, 0, 0, 0);
    finder->setSpacing(3);
    find = new QLineEdit;
    find->setPlaceholderText("在文中查找");
    find->setClearButtonEnabled(true);
    find->setAccessibleName("在当前笔记中查找");
    counter = new QLabel;
    counter->setObjectName("muted");
    auto *up = Art::tool(Art::Up, "上一个匹配  ·  Shift+Enter", 28);
    auto *down = Art::tool(Art::Down, "下一个匹配  ·  Enter", 28);
    auto *x = Art::tool(Art::Close, "结束查找", 28);
    finder->addWidget(find, 1);
    finder->addWidget(counter);
    finder->addWidget(up);
    finder->addWidget(down);
    finder->addWidget(x);
    findBox->hide();
    outer->addWidget(findBox);
    view = new QTextBrowser;
    view->setAccessibleName("笔记正文");
    view->setOpenExternalLinks(false);
    view->setOpenLinks(false);
    view->setFrameShape(QFrame::NoFrame);
    view->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    view->setTabStopDistance(32);
    outer->addWidget(view, 1);
    auto *bottom = new QHBoxLayout;
    bottom->setSpacing(7);
    auto *obsidian = new QPushButton(Art::icon(Art::Obsidian, QColor("#b8abff")), " Obsidian");
    auto *open = new QPushButton(Art::icon(Art::Open), " 打开原文件");
    auto *copy = Art::tool(Art::Copy, "复制文件路径");
    bottom->addWidget(open);
    bottom->addWidget(obsidian);
    bottom->addStretch();
    bottom->addWidget(copy);
    outer->addLayout(bottom);
    outline = new QMenu(this);
    connect(outlineBtn, &QPushButton::clicked, this,
            [this] { outline->popup(outlineBtn->mapToGlobal({0, outlineBtn->height() + 4})); });
    connect(backBtn, &QPushButton::clicked, this, [this] {
        if (back)
            back();
    });
    connect(prevBtn, &QPushButton::clicked, this, [this] {
        if (step)
            step(-1);
    });
    connect(nextBtn, &QPushButton::clicked, this, [this] {
        if (step)
            step(1);
    });
    connect(starBtn, &QPushButton::clicked, this, [this] {
        if (favorite)
            favorite(noteId);
    });
    connect(dismissBtn, &QPushButton::clicked, this, [this] {
        if (dismiss)
            dismiss();
    });
    connect(focusBtn, &QPushButton::clicked, this, [this] {
        if (toggleFocus)
            toggleFocus();
    });
    connect(open, &QPushButton::clicked, this, [this] {
        if (openFile)
            openFile(noteId);
    });
    connect(obsidian, &QPushButton::clicked, this, [this] {
        if (openObsidian)
            openObsidian(noteId);
    });
    connect(copy, &QPushButton::clicked, this, [this] {
        if (noteId < 0)
            return;
        QApplication::clipboard()->setText(
            QDir::toNativeSeparators(QDir(lib.root).filePath(lib.notes.at(noteId).rel)));
        if (status)
            status("已复制文件路径");
    });
    connect(typeButton, &QPushButton::clicked, this, [this, typeButton] {
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for (int size : {13, 15, 17, 19, 22}) {
            auto *action = menu->addAction(QString("字号  %1").arg(size));
            action->setCheckable(true);
            action->setChecked(size == textSize);
            connect(action, &QAction::triggered, this, [this, size] { setPointSize(size); });
        }
        menu->popup(typeButton->mapToGlobal({0, typeButton->height() + 4}));
    });
    connect(view, &QTextBrowser::anchorClicked, this, &Reader::openLink);
    connect(findButton, &QPushButton::clicked, this, &Reader::beginFind);
    connect(find, &QLineEdit::textChanged, this,
            [this](const QString &s) { highlight(s.isEmpty() ? QStringList() : QStringList{s}, true); });
    connect(find, &QLineEdit::returnPressed, this,
            [this] { moveMatch((QApplication::keyboardModifiers() & Qt::ShiftModifier) ? -1 : 1); });
    connect(up, &QPushButton::clicked, this, [this] { moveMatch(-1); });
    connect(down, &QPushButton::clicked, this, [this] { moveMatch(1); });
    connect(x, &QPushButton::clicked, this, [this] { closeFind(); });
    connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this,
            [this] { meter->setValue(qRound(1000 * progress())); });
    refit.setSingleShot(true);
    refit.setInterval(70);
    connect(&refit, &QTimer::timeout, this, &Reader::scaleImages);
}

QString Reader::markdown(const Note &note) {
    // Tokenize before handing off to Qt so links and images inside code stay literal.
    static const QRegularExpression token(
        R"rx((`+)([^\n]*?)\1|(!?)\[\[([^\]\n]+)\]\]|!\[([^\]\n]*)\]\(([^\n]*?)\))rx");
    static const QRegularExpression fence(R"(^\s{0,3}(`{3,}|~{3,}))");
    QStringList input = stripFront(note.raw).split('\n');
    QString delimiter;
    for (auto &line : input) {
        const auto marker = fence.match(line).captured(1);
        if (!marker.isEmpty()) {
            if (delimiter.isEmpty())
                delimiter = marker;
            else if (marker.startsWith(delimiter))
                delimiter.clear();
            continue;
        }
        if (!delimiter.isEmpty() || line.startsWith("    ") || line.startsWith('\t'))
            continue;
        auto iterator = token.globalMatch(line);
        QString out;
        int pos = 0;
        while (iterator.hasNext()) {
            const auto m = iterator.next();
            out += line.mid(pos, m.capturedStart() - pos);
            pos = m.capturedEnd();
            if (!m.captured(1).isEmpty()) {
                out += m.captured();
                continue;
            }
            const bool wiki = !m.captured(4).isEmpty();
            QString path = wiki ? m.captured(4).section('|', 0, 0) : m.captured(6);
            path = QUrl::fromPercentEncoding(path.trimmed().toUtf8());
            const QString alias = wiki ? m.captured(4).section('|', 1).trimmed() : m.captured(5);
            bool embed = !wiki || !m.captured(3).isEmpty();
            if (!wiki) {
                path.remove(QRegularExpression(R"rx(\s+["'].*["']$)rx"));
                if (path.startsWith('<') && path.endsWith('>'))
                    path = path.mid(1, path.size() - 2);
            }
            const QString rel = path.section('#', 0, 0);
            QString picture = embed ? lib.resolveImage(noteId, rel) : QString();
            if (!picture.isEmpty()) {
                int width = wiki ? alias.section('x', 0, 0).toInt() : 0;
                pictures.append(
                    {picture, qMax(0, width), QFileInfo(picture).lastModified().toMSecsSinceEpoch()});
                // Qt treats soft line breaks as spaces. Separate block images
                // so their height cannot stretch a neighbouring highlighted line.
                const bool standalone = !line.trimmed().startsWith('|');
                if (standalone)
                    out += "\n\n";
                out += "![图片](picture:/" + QString::number(pictures.size() - 1) + ")";
                if (standalone)
                    out += "\n\n";
            } else if (wiki && (!embed || lib.resolveNote(noteId, rel) >= 0)) {
                const QString label = escaped(alias.isEmpty() ? path : alias);
                const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(path));
                out += "[" + label + "](wiki:/" + encoded + ")";
            } else {
                const auto caption = alias.isEmpty() ? QFileInfo(rel).fileName() : alias;
                out += "（图片未载入 · " + escaped(caption) + "）";
            }
        }
        line = out + line.mid(pos);
    }
    return input.join('\n');
}

void Reader::openLink(const QUrl &url) {
    if (noteId < 0)
        return;
    if (url.scheme() == "picture") {
        bool ok = false;
        int i = url.path().mid(1).toInt(&ok);
        if (ok && i >= 0 && i < pictures.size()) {
            const auto image = view->document()->resource(QTextDocument::ImageResource, url).value<QImage>();
            if (!image.isNull())
                showPicture(this, image, QFileInfo(pictures.at(i).path).fileName());
        }
        return;
    }
    if (url.scheme() == "http" || url.scheme() == "https") {
        if (!QDesktopServices::openUrl(url) && status)
            status("无法在浏览器打开链接");
        return;
    }
    if (!url.scheme().isEmpty() && url.scheme() != "wiki") {
        if (status)
            status("只支持笔记链接和网页链接");
        return;
    }
    const bool wiki = url.scheme() == "wiki";
    const QString target = wiki ? url.path(QUrl::FullyDecoded).mid(1) : url.path(QUrl::FullyDecoded);
    const QString anchor = wiki ? target.section('#', 1) : url.fragment(QUrl::FullyDecoded);
    int dest = lib.resolveNote(noteId, target.section('#', 0, 0));
    if (dest < 0) {
        if (status)
            status("未找到唯一的目标笔记，请检查双链路径");
    } else if (follow)
        follow(dest, anchor);
}

void Reader::display(int id, double where, const QStringList &terms, const QString &heading) {
    if (id < 0 || id >= lib.notes.size())
        return;
    ++generation;
    noteId = id;
    query = terms;
    const auto &n = lib.notes.at(id);
    setBookmarked(reading.favorites.contains(n.rel));
    findBox->hide();
    find->clear();
    matches.clear();
    imageCursors.clear();
    pictures.clear();
    name->setText(n.title);
    name->setToolTip(n.title);
    location->setToolTip(n.rel);
    location->setText(
        location->fontMetrics().elidedText(n.rel, Qt::ElideMiddle, qBound(230, width() - 45, 820)));
    view->setUpdatesEnabled(false);
    auto *doc = new LocalDocument(view);
    doc->setUndoRedoEnabled(false);
    doc->setDefaultFont(Art::font(textSize));
    doc->setDocumentMargin(2);
    if (n.markdown()) {
        const QString body = markdown(n);
        // setMarkdown clears resources, so register the decoded images afterwards.
        doc->setMarkdown(body, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
                                   QTextDocument::MarkdownNoHTML);
        for (int i = 0; i < pictures.size(); ++i) {
            QImageReader decoder(pictures.at(i).path);
            decoder.setAutoTransform(true);
            const auto original = decoder.size();
            if (original.isValid() && (original.width() > 1800 || original.height() > 2400))
                decoder.setScaledSize(original.scaled(1800, 2400, Qt::KeepAspectRatio));
            const QImage img = decoder.read();
            if (!img.isNull())
                doc->addResource(QTextDocument::ImageResource, QUrl("picture:/" + QString::number(i)), img);
        }
    } else {
        doc->setPlainText(n.raw);
    }
    replaceDocument(view, doc);
    styleDocument();
    scaleImages();
    view->setUpdatesEnabled(true);
    restoreProgress(where, heading);
}

void Reader::styleDocument() {
    auto *doc = view->document();
    outline->clear();
    QVector<QPair<QTextCursor, QTextCharFormat>> edits;
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    const bool cpp = lib.notes.at(noteId).rel.endsWith(".cpp", Qt::CaseInsensitive);
    for (auto block = doc->begin(); block.isValid(); block = block.next()) {
        cursor.setPosition(block.position());
        auto fmt = block.blockFormat();
        const int level = fmt.headingLevel();
        const bool code = cpp || fmt.hasProperty(QTextFormat::BlockCodeFence) ||
                          fmt.hasProperty(QTextFormat::BlockCodeLanguage);
        const bool quote = fmt.intProperty(QTextFormat::BlockQuoteLevel) > 0;
        const bool hasImage = block.text().contains(QChar::ObjectReplacementCharacter);
        fmt.setLineHeight(hasImage ? 100 : code ? 128 : 148, QTextBlockFormat::ProportionalHeight);
        fmt.setTopMargin(level ? 13 : 0);
        fmt.setBottomMargin(level ? 8 : (code || !lib.notes.at(noteId).markdown() ? 0 : 6));
        if (quote || code) {
            fmt.setBackground(QColor(code ? "#080e1f" : "#171f3b"));
            fmt.setLeftMargin(quote ? 16 : 9);
            fmt.setRightMargin(7);
        }
        cursor.setBlockFormat(fmt);
        if (level) {
            const auto title = QString(2 * (level - 1), ' ') + block.text().left(44).replace("&", "&&");
            auto *item = outline->addAction(title);
            int pos = block.position();
            connect(item, &QAction::triggered, this, [this, pos] { jumpTo(pos); });
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            if (!fragment.isValid())
                continue;
            auto f = fragment.charFormat();
            QTextCursor range(doc);
            range.setPosition(fragment.position());
            range.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
            if (f.isImageFormat()) {
                imageCursors.append(range);
                continue;
            }
            const bool fixed = code || f.fontFixedPitch();
            if (level) {
                f.setProperty(QTextFormat::FontPixelSize, textSize + qMax(1, 9 - 2 * level));
                f.setFontWeight(QFont::DemiBold);
                f.setForeground(QColor("#c1caff"));
            } else if (fixed) {
                f.setFontFamily("Consolas");
                f.setProperty(QTextFormat::FontPixelSize, textSize);
                f.setForeground(QColor(code ? "#a1e6da" : "#ffcf91"));
                if (!code)
                    f.setBackground(QColor("#25273a"));
            } else if (quote)
                f.setForeground(QColor("#bbc8ec"));
            if (f.isAnchor()) {
                f.setForeground(QColor("#83c3ff"));
                f.setFontUnderline(true);
            }
            if (f != fragment.charFormat())
                edits.append({range, f});
        }
        if (auto *table = cursor.currentTable()) {
            auto cell = table->cellAt(cursor);
            if (cell.isValid() && cell.row() == 0 && cell.column() == 0) {
                auto t = table->format();
                t.setBorder(.7);
                t.setBorderBrush(QColor("#435175"));
                t.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                t.setCellPadding(5);
                t.setCellSpacing(0);
                table->setFormat(t);
            }
        }
    }
    for (auto &edit : edits)
        edit.first.setCharFormat(edit.second);
    cursor.endEditBlock();
    outlineBtn->setEnabled(!outline->actions().isEmpty());
}

void Reader::scaleImages() {
    if (noteId < 0 || imageCursors.isEmpty())
        return;
    const int available = qMax(80, view->viewport()->width() - 24);
    for (auto &c : imageCursors) {
        auto fmt = c.charFormat().toImageFormat();
        if (!fmt.isValid())
            continue;
        QUrl url(fmt.name());
        int i = url.path().mid(1).toInt();
        if (i < 0 || i >= pictures.size())
            continue;
        auto image = view->document()->resource(QTextDocument::ImageResource, url).value<QImage>();
        if (image.isNull())
            continue;
        int requested = pictures.at(i).width;
        int w = qMin(available, requested ? requested : image.width());
        if (fmt.width() == w && fmt.isAnchor())
            continue;
        fmt.setAnchor(true);
        fmt.setAnchorHref(fmt.name());
        fmt.setToolTip("点击放大，滚轮缩放");
        fmt.setWidth(w);
        fmt.setHeight(w * double(image.height()) / image.width());
        c.setCharFormat(fmt);
    }
}

void Reader::resizeEvent(QResizeEvent *e) {
    QFrame::resizeEvent(e);
    const int inset = qMax(16, (width() - 850) / 2);
    layout()->setContentsMargins(inset, 12, inset, 12);
    if (noteId >= 0) {
        location->setText(location->fontMetrics().elidedText(lib.notes.at(noteId).rel, Qt::ElideMiddle,
                                                             qBound(230, width() - 45, 820)));
        refit.start();
    }
}

void Reader::setBookmarked(bool saved) {
    starBtn->setIcon(
        Art::icon(saved ? Art::Saved : Art::Bookmark, saved ? QColor("#ffcb80") : QColor("#bac8e6")));
    starBtn->setToolTip(saved ? "取消收藏  ·  Ctrl+D" : "收藏  ·  Ctrl+D");
    starBtn->setAccessibleName(starBtn->toolTip());
}
void Reader::setNavigation(bool previous, bool next, bool linked, bool focused) {
    prevBtn->setEnabled(previous);
    nextBtn->setEnabled(next);
    backBtn->setVisible(linked);
    focusBtn->setIcon(Art::icon(focused ? Art::Shrink : Art::Expand));
    focusBtn->setToolTip(focused ? "退出专注  ·  F11" : "专注阅读  ·  F11");
    focusBtn->setAccessibleName(focusBtn->toolTip());
}
void Reader::setPointSize(int size) {
    textSize = qBound(12, size, 24);
    if (noteId >= 0)
        display(noteId, progress(), query);
}
double Reader::progress() const {
    const auto *bar = view->verticalScrollBar();
    return bar->maximum() > 0 ? double(bar->value()) / bar->maximum() : 0.;
}
bool Reader::retainIfUnchanged(const Library &next, int id) {
    if (id < 0 || noteId < 0 || lib.root != next.root)
        return false;
    const auto &old = lib.notes.at(noteId);
    const auto &note = next.notes.at(id);
    if (note.rel != old.rel || note.raw != old.raw || note.title != old.title)
        return false;
    if (note.markdown() && note.raw.contains("![")) {
        if (next.images != lib.images)
            return false;
        for (const auto &image : pictures) {
            if (QFileInfo(image.path).lastModified().toMSecsSinceEpoch() != image.modified)
                return false;
        }
    }
    // The owner immediately swaps in next. Only the index can change for an
    // unmodified document, so its selection, outline and find state stay intact.
    noteId = id;
    return true;
}
void Reader::reset() {
    ++generation;
    noteId = -1;
    query.clear();
    matches.clear();
    imageCursors.clear();
    pictures.clear();
    replaceDocument(view, new LocalDocument(view));
    findBox->hide();
    outline->clear();
    name->clear();
    location->clear();
}

void Reader::jumpTo(int position) {
    auto *doc = view->document();
    QTextCursor cursor(doc);
    cursor.setPosition(qBound(0, position, doc->characterCount() - 1));
    view->setTextCursor(cursor);
    const auto rect = doc->documentLayout()->blockBoundingRect(cursor.block());
    view->verticalScrollBar()->setValue(qMax(0, qRound(rect.top()) - 8));
}
void Reader::restoreProgress(double fraction, QString heading) {
    auto serial = generation;
    QTimer::singleShot(0, this, [this, serial, fraction, heading] {
        if (generation != serial || noteId < 0)
            return;
        scaleImages();
        if (!heading.isEmpty()) {
            for (auto b = view->document()->begin(); b.isValid(); b = b.next()) {
                if (b.blockFormat().headingLevel() && anchorKey(b.text()) == anchorKey(heading)) {
                    jumpTo(b.position());
                    return;
                }
            }
            if (status)
                status("已打开笔记，未找到该小节");
        }
        auto *bar = view->verticalScrollBar();
        bar->setValue(qRound(bar->maximum() * fraction));
        meter->setValue(qRound(progress() * 1000));
        if (findBox->isHidden())
            highlight(query, fraction == 0 && !query.isEmpty());
    });
}
void Reader::beginFind() {
    if (noteId < 0)
        return;
    findBox->show();
    if (!view->textCursor().selectedText().isEmpty())
        find->setText(view->textCursor().selectedText().left(128));
    else if (find->text().isEmpty() && !query.isEmpty())
        find->setText(query.first());
    else
        highlight(find->text().isEmpty() ? QStringList() : QStringList{find->text()}, false);
    find->setFocus();
    find->selectAll();
}
bool Reader::closeFind() {
    if (findBox->isHidden())
        return false;
    findBox->hide();
    highlight(query, false);
    view->setFocus();
    return true;
}
void Reader::highlight(const QStringList &terms, bool jump) {
    matches.clear();
    findOffset = -1;
    for (const auto &term : terms) {
        if (term.isEmpty())
            continue;
        int from = 0;
        while (matches.size() < 1500) {
            auto cursor = view->document()->find(term, from);
            if (cursor.isNull())
                break;
            matches.append(cursor);
            from = cursor.selectionEnd();
        }
    }
    std::sort(matches.begin(), matches.end(), [](const QTextCursor &a, const QTextCursor &b) {
        return a.selectionStart() < b.selectionStart();
    });
    if (!jump && !matches.isEmpty())
        findOffset = 0;
    moveMatch(jump ? 1 : 0);
}
void Reader::moveMatch(int step) {
    if (!matches.isEmpty()) {
        findOffset = findOffset < 0 ? (step < 0 ? matches.size() - 1 : 0)
                                    : (findOffset + matches.size() + step) % matches.size();
        if (step)
            jumpTo(matches[findOffset].selectionStart());
    }
    counter->setText(matches.isEmpty() ? "0 / 0"
                                       : QString("%1 / %2").arg(findOffset + 1).arg(matches.size()));
    QList<QTextEdit::ExtraSelection> selections;
    for (int i = 0; i < matches.size(); ++i) {
        QTextEdit::ExtraSelection s;
        s.cursor = matches.at(i);
        const bool active = i == findOffset;
        s.format.setForeground(QColor(active ? "#241d32" : "#ffffff"));
        s.format.setBackground(QColor(active ? "#ffd38d" : "#554c8d"));
        selections.append(s);
    }
    view->setExtraSelections(selections);
}
