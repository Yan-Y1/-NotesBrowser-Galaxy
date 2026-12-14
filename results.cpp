#include "results.h"
#include <algorithm>

namespace {
QString fileSize(qint64 size) {
    return size < 1024 ? QString::number(size) + " B" : QString::number(size / 1024., 'f', 1) + " KB";
}
void plain(QPainter &p, QRect rect, const QString &text, QFont font, QColor color,
           Qt::Alignment alignment = Qt::AlignLeft) {
    p.setPen(color);
    p.setFont(font);
    p.drawText(rect, alignment | Qt::AlignVCenter | Qt::TextSingleLine,
               p.fontMetrics().elidedText(text, Qt::ElideRight, qMax(0, rect.width())));
}

// Fit a bounded number of lines. QTextLayout keeps measuring, wrapping and
// highlighting consistent even for mixed Chinese, Latin and code identifiers.
void lines(QPainter &p, QRect rect, QString text, const QFont &font, QColor color, int limit,
           const QStringList &terms) {
    if (rect.width() <= 0)
        return;
    const QFontMetrics fm(font);
    text = text.left(300).simplified();
    QTextLayout layout(text, font, p.device());
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    layout.beginLayout();
    QStringList rows;
    for (int i = 0; i < limit; ++i) {
        auto line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(rect.width());
        if (i + 1 == limit)
            rows << fm.elidedText(text.mid(line.textStart()), Qt::ElideRight, rect.width());
        else
            rows << text.mid(line.textStart(), line.textLength());
    }
    layout.endLayout();
    const int height = rect.height() / limit;
    p.setFont(font);
    p.setPen(color);
    for (int i = 0; i < rows.size(); ++i) {
        const auto &value = rows.at(i);
        const QPoint point = rect.topLeft() + QPoint(0, i * height + (height - fm.height()) / 2);
        if (terms.isEmpty()) {
            p.drawText(point + QPoint(0, fm.ascent()), value);
            continue;
        }
        QTextLayout rich(value, font, p.device());
        QVector<QTextLayout::FormatRange> spans;
        for (const auto &term : terms) {
            if (term.isEmpty())
                continue;
            int pos = 0;
            while ((pos = value.indexOf(term, pos, Qt::CaseInsensitive)) >= 0) {
                QTextLayout::FormatRange f;
                f.start = pos;
                f.length = term.size();
                f.format.setBackground(QColor("#504586"));
                f.format.setForeground(QColor("#fff7d5"));
                spans.append(f);
                pos += term.size();
            }
        }
        rich.setFormats(spans);
        rich.beginLayout();
        auto line = rich.createLine();
        if (line.isValid())
            line.setLineWidth(rect.width() + 3);
        rich.endLayout();
        rich.draw(&p, point);
    }
}

class ResultDelegate final : public QStyledItemDelegate {
    ResultView *view;

public:
    explicit ResultDelegate(ResultView *list) : QStyledItemDelegate(list), view(list) {}
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return view->gridSize();
    }
    void paint(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index) const override {
        auto &p = *painter;
        const auto &m = *view->items;
        const auto &hit = m.results.at(index.row());
        const auto &n = m.lib.notes.at(hit.id);
        const bool dense = view->compact();
        const bool selected = view->previewId() == hit.id;
        const bool nav = view->hasFocus() && view->currentIndex() == index;
        const double hover = view->hoverIndex() == index.row() ? view->highlight() : 0;
        const auto accent = Art::accent(n.topic);
        const auto chipColor = QColor("#aab9d6");
        const bool saved = m.reading.favorites.contains(n.rel);
        const QRect box = opt.rect.adjusted(6, 5, -6, -5);
        p.save();
        p.setClipRect(box);
        p.setRenderHint(QPainter::Antialiasing);
        const int x = box.x(), y = box.y(), w = box.width(), h = box.height();
        QLinearGradient bg(box.topLeft(), box.bottomRight());
        bg.setColorAt(0, selected ? QColor("#202b4d") : QColor("#141b31"));
        bg.setColorAt(1, QColor("#10162a"));
        const auto stroke = selected ? accent : nav ? QColor("#9aaaff") : QColor("#26314c");
        p.setPen(QPen(stroke, selected ? 1.6 : 1.));
        p.setBrush(bg);
        const QRectF inset = QRectF(box).adjusted(1, 1, -1, -1);
        const int radius = dense ? 11 : 15;
        p.drawRoundedRect(inset, radius, radius);
        QRadialGradient aura(box.topRight(), dense ? 180 : 220);
        aura.setColorAt(0, Art::alpha(accent, int(16 + hover * 37)));
        aura.setColorAt(1, Art::alpha(accent, 0));
        p.setBrush(aura);
        p.setPen(QPen(Art::alpha(accent, int(hover * 155)), 1.2));
        p.drawRoundedRect(inset, radius, radius);
        const auto &topic = topics().at(n.topic);
        const QString body = hit.excerpt.isEmpty() ? n.summary : hit.excerpt;
        const auto bookmark = view->bookmarkBox(opt.rect);
        if (saved || hover > 0 || nav || !dense)
            Art::glyph(p, QRectF(bookmark.center() - QPoint(8, 8), QSize(17, 17)),
                       saved ? Art::Saved : Art::Bookmark,
                       saved       ? QColor("#ffc777")
                       : hover > 0 ? QColor("#d5defa")
                                   : QColor("#8191b4"));
        if (!dense) {
            Art::planet(p, QPointF(x + 28, y + 25), 9.3, n.topic);
            plain(p, {x + 45, y + 11, w - 98, 28}, topic.shortName, Art::font(12, QFont::Medium), accent);
            lines(p, {x + 18, y + 44, w - 36, 44}, n.title, Art::font(16, QFont::DemiBold), QColor("#f3f6ff"),
                  2, m.terms);
            lines(p, {x + 18, y + 91, w - 36, 42}, body, Art::font(13), QColor("#b0beda"), 2, m.terms);
            p.setPen(QColor("#27314a"));
            p.drawLine(x + 18, y + h - 38, x + w - 18, y + h - 38);
            int left = x + 18;
            if (n.star) {
                Art::glyph(p, {double(left), double(y + h - 27), 15, 15}, Art::Star, QColor("#ffce85"));
                left += 21;
            }
            plain(p, {left, y + h - 34, 94, 28}, n.date(), Art::font(12), chipColor);
            QString meta = n.tags.isEmpty() ? fileSize(n.size) : "#" + n.tags.mid(0, 2).join("  #");
            plain(p, {left + 98, y + h - 34, x + w - left - 116, 28}, meta, Art::font(12), chipColor,
                  Qt::AlignRight);
        } else {
            Art::planet(p, QPointF(x + 27, y + h / 2), 12, n.topic);
            const int reserve = w > 610 ? 212 : w > 405 ? 133 : 46;
            lines(p, {x + 51, y + 12, w - 51 - reserve, 22}, n.title, Art::font(15, QFont::DemiBold),
                  QColor("#f3f6ff"), 1, m.terms);
            lines(p, {x + 51, y + 38, w - 51 - reserve, 21}, body, Art::font(12), QColor("#a5b3cd"), 1,
                  m.terms);
            if (w > 610)
                plain(p, {x + w - 206, y + 9, 154, 27}, topic.shortName, Art::font(12), accent,
                      Qt::AlignRight);
            if (w > 405)
                plain(p, {x + w - 132, y + (w > 610 ? 35 : 21), 84, 25}, n.date(), Art::font(12), chipColor,
                      Qt::AlignRight);
        }
        p.restore();
    }
};
} // namespace

ResultModel::ResultModel(const Library &library, const ReadingState &state, QObject *parent)
    : QAbstractListModel(parent), lib(library), reading(state) {
}
int ResultModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : results.size();
}
int ResultModel::id(int row) const {
    return row >= 0 && row < results.size() ? results.at(row).id : -1;
}
int ResultModel::rowOf(int id) const {
    for (int i = 0; i < results.size(); ++i)
        if (results.at(i).id == id)
            return i;
    return -1;
}
QVariant ResultModel::data(const QModelIndex &index, int role) const {
    const int i = id(index.row());
    if (i < 0 || i >= lib.notes.size())
        return {};
    const auto &n = lib.notes.at(i);
    if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole)
        return n.title;
    if (role == Qt::ToolTipRole)
        return "<b>" + n.title.toHtmlEscaped() + "</b><br>" + n.rel.toHtmlEscaped();
    if (role == Qt::UserRole)
        return i;
    return {};
}
void ResultModel::apply(const Query &query) {
    auto next = searchNotes(lib, reading, query);
    beginResetModel();
    terms = queryTerms(query.text);
    results = std::move(next);
    endResetModel();
}
void ResultModel::changed(int id) {
    int row = rowOf(id);
    if (row >= 0)
        emit dataChanged(index(row), index(row));
}

ResultView::ResultView(const Library &library, const ReadingState &reading) {
    setObjectName("results");
    items = new ResultModel(library, reading, this);
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setResizeMode(QListView::Adjust);
    setWrapping(true);
    setFlow(QListView::LeftToRight);
    setUniformItemSizes(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setMouseTracking(true);
    setFrameShape(QFrame::NoFrame);
    setAccessibleName("笔记列表");
    setModel(items);
    setItemDelegate(new ResultDelegate(this));
    setSpacing(0);
    connect(items, &QAbstractItemModel::modelReset, this, [this] {
        hover = -1;
        pressedId = -1;
        savedPressed = false;
        arrange();
    });
    fade.setDuration(135);
    fade.setStartValue(0.0);
    fade.setEndValue(1.0);
    connect(&fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        glow = v.toDouble();
        if (hover >= 0)
            viewport()->update(visualRect(items->index(hover)));
    });
    arrange();
}

void ResultView::setCompact(bool on) {
    if (dense == on)
        return;
    dense = on;
    arrange();
    if (currentIndex().isValid())
        scrollTo(currentIndex());
}
void ResultView::arrange() {
    int w = qMax(1, viewport()->width());
    const int cols = dense ? 1 : qMax(1, w / 294);
    const QSize cell(qMax(1, (w - 2) / cols), dense ? 82 : 192);
    if (gridSize() != cell) {
        setGridSize(cell);
        scheduleDelayedItemsLayout();
    }
    verticalScrollBar()->setSingleStep(dense ? 32 : 54);
}
void ResultView::resizeEvent(QResizeEvent *e) {
    QListView::resizeEvent(e);
    arrange();
}
void ResultView::showId(int id, bool scroll) {
    auto index = items->index(items->rowOf(id));
    if (index.isValid()) {
        if (scroll) {
            setCurrentIndex(index);
            scrollTo(index);
        } else
            selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    }
}
void ResultView::step(int delta) {
    if (!items->rowCount())
        return;
    const int active = items->rowOf(previewing);
    const int row = qBound(0, (active < 0 ? currentIndex().row() : active) + delta, items->rowCount() - 1);
    if (preview)
        preview(items->id(row));
}
void ResultView::setPreviewId(int id) {
    previewing = id;
    viewport()->update();
}
QRect ResultView::bookmarkBox(const QRect &rect) const {
    return QRect(rect.right() - 48, dense ? rect.center().y() - 16 : rect.top() + 14, 32, 32);
}
void ResultView::hoverAt(QPoint pos) {
    const auto i = indexAt(pos);
    if (hover != i.row()) {
        fade.stop();
        if (hover >= 0)
            viewport()->update(visualRect(items->index(hover)));
        hover = i.row();
        glow = 0;
        if (hover >= 0)
            fade.start();
    }
    viewport()->setCursor(hover >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
}
void ResultView::leaveEvent(QEvent *e) {
    hoverAt(QPoint(-2, -2));
    QListView::leaveEvent(e);
}
void ResultView::scrollContentsBy(int dx, int dy) {
    QListView::scrollContentsBy(dx, dy);
    if (viewport()->underMouse())
        hoverAt(viewport()->mapFromGlobal(QCursor::pos()));
}
void ResultView::mouseMoveEvent(QMouseEvent *e) {
    hoverAt(e->pos());
    QListView::mouseMoveEvent(e);
}
void ResultView::mousePressEvent(QMouseEvent *e) {
    const auto i = indexAt(e->pos());
    pressedId = items->id(i.row());
    savedPressed = i.isValid() && bookmarkBox(visualRect(i)).contains(e->pos());
    if (!savedPressed)
        QListView::mousePressEvent(e);
}
void ResultView::mouseReleaseEvent(QMouseEvent *e) {
    const auto i = indexAt(e->pos());
    const int id = items->id(i.row());
    const bool star = savedPressed;
    const int pressed = pressedId;
    pressedId = -1;
    savedPressed = false;
    if (!star)
        QListView::mouseReleaseEvent(e);
    if (id < 0 || id != pressed || e->button() != Qt::LeftButton)
        return;
    if (star) {
        if (bookmarkBox(visualRect(i)).contains(e->pos()) && favorite)
            favorite(id);
    } else if (preview)
        preview(id);
}
void ResultView::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    // Opening the reader may reflow the grid between the two clicks.
    if (previewing >= 0 && open)
        open(previewing);
}
void ResultView::contextMenuEvent(QContextMenuEvent *e) {
    int id = items->id(indexAt(e->pos()).row());
    if (id >= 0 && menu)
        menu(id);
}
void ResultView::keyPressEvent(QKeyEvent *e) {
    const int id = items->id(currentIndex().row());
    if (id >= 0 && (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space)) {
        if (preview)
            preview(id);
        return;
    }
    QListView::keyPressEvent(e);
}
void ResultView::paintEvent(QPaintEvent *e) {
    QListView::paintEvent(e);
    if (items->rowCount())
        return;
    QPainter p(viewport());
    int y = qMax(16, viewport()->height() / 3 - 42);
    Art::glyph(p, {double(viewport()->width() / 2 - 19), double(y), 38, 38}, Art::Search, QColor("#808cef"));
    plain(p, {10, y + 50, viewport()->width() - 20, 30}, emptyText, Art::font(18, QFont::DemiBold),
          QColor("#f5f7ff"), Qt::AlignHCenter);
    plain(p, {10, y + 84, viewport()->width() - 20, 25}, emptyTip, Art::font(13), QColor("#b3bfdc"),
          Qt::AlignHCenter);
}

namespace {
class SideDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &i) const override {
        return {180, i.data(Qt::UserRole).toString().isEmpty() ? 39 : 42};
    }
    void paint(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index) const override {
        auto &p = *painter;
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        const auto key = index.data(Qt::UserRole).toString();
        const auto name = index.data().toString();
        auto box = opt.rect.adjusted(9, 2, -9, -2);
        const int x = box.x(), y = box.center().y();
        const bool active = opt.state & QStyle::State_Selected;
        const bool hover = opt.state & QStyle::State_MouseOver;
        if (key.isEmpty()) {
            plain(p, box.adjusted(13, 6, -4, 0), name, Art::font(12, QFont::DemiBold), QColor("#8a98bc"));
            p.restore();
            return;
        }
        if (active || hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(active ? QColor("#252c50") : QColor("#161e38"));
            p.drawRoundedRect(box, 9, 9);
        }
        const auto color = active ? QColor("#eff3ff") : QColor("#b9c4dd");
        const int topic = index.data(Qt::UserRole + 2).toInt();
        if (topic >= 0)
            Art::planet(p, {double(x + 22), double(y)}, 8.6, topic);
        else {
            auto icon = key == "all"     ? Art::Books
                        : key == "stars" ? Art::Star
                        : key == "saved" ? Art::Bookmark
                                         : Art::Clock;
            Art::glyph(p, {double(x + 13), double(y - 9), 18, 18}, icon,
                       active ? QColor("#b9b4ff") : QColor("#a2b4d7"));
        }
        plain(p, box.adjusted(42, 0, -43, 0), name, Art::font(13, active ? QFont::DemiBold : QFont::Normal),
              color);
        plain(p, box.adjusted(box.width() - 46, 0, -12, 0), index.data(Qt::UserRole + 1).toString(),
              Art::font(13, QFont::Normal, true), active ? QColor("#cdcaff") : QColor("#94a4c6"),
              Qt::AlignRight);
        p.restore();
    }
};
} // namespace
TopicSidebar::TopicSidebar() {
    setObjectName("topics");
    setAccessibleName("按主题筛选");
    setFixedWidth(222);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setMouseTracking(true);
    viewport()->setCursor(Qt::PointingHandCursor);
    setItemDelegate(new SideDelegate(this));
}
QString TopicSidebar::scopeName(const QString &key) {
    if (key == "all")
        return "全部笔记";
    if (key == "stars")
        return "重点笔记";
    if (key == "saved")
        return "我的收藏";
    if (key == "recent")
        return "最近阅读";
    return topics().at(topicIndex(key)).name;
}
QString TopicSidebar::scope() const {
    return currentItem() ? currentItem()->data(Qt::UserRole).toString() : QString("all");
}
void TopicSidebar::selectScope(const QString &key) {
    for (int i = 0; i < count(); ++i)
        if (item(i)->data(Qt::UserRole).toString() == key) {
            setCurrentRow(i);
            return;
        }
    setCurrentRow(1);
}
void TopicSidebar::rebuild(const Library &lib, const ReadingState &state, QString key) {
    QSignalBlocker blocker(this);
    clear();
    auto add = [&](const QString &name, const QString &k, int n, int id = -1) {
        auto *row = new QListWidgetItem(name, this);
        row->setData(Qt::UserRole, k);
        row->setData(Qt::UserRole + 1, n);
        row->setData(Qt::UserRole + 2, id);
        if (k.isEmpty())
            row->setFlags(Qt::NoItemFlags);
        else
            row->setToolTip(scopeName(k));
    };
    add("我的笔记", {}, 0);
    add("全部笔记", "all", lib.notes.size());
    add("重点笔记", "stars", lib.stars);
    add("我的收藏", "saved", 0);
    add("最近阅读", "recent", 0);
    add("知识主题", {}, 0);
    for (int i = 0; i < lib.counts.size(); ++i) {
        if (lib.counts.at(i))
            add(topics().at(i).shortName, topics().at(i).key, lib.counts.at(i), i);
    }
    updateCounts(lib, state);
    selectScope(key);
}
void TopicSidebar::updateCounts(const Library &lib, const ReadingState &state) {
    int saved = 0, recent = 0;
    for (const auto &path : state.favorites)
        if (lib.index(path) >= 0)
            ++saved;
    for (const auto &path : state.recent)
        if (lib.index(path) >= 0)
            ++recent;
    for (int i = 0; i < count(); ++i) {
        const auto key = item(i)->data(Qt::UserRole).toString();
        if (key == "saved")
            item(i)->setData(Qt::UserRole + 1, saved);
        if (key == "recent")
            item(i)->setData(Qt::UserRole + 1, recent);
    }
}

LibraryHeading::LibraryHeading() {
    setFixedHeight(122);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}
void LibraryHeading::display(const Query &query, int count) {
    scope = query.scope;
    const bool section = scope == "all" || scope == "saved" || scope == "stars" || scope == "recent";
    topic = section ? -1 : topicIndex(scope);
    auto name = TopicSidebar::scopeName(scope);
    title = query.text.trimmed().isEmpty() ? name : "搜索结果";
    subtitle =
        query.text.trimmed().isEmpty()
            ? QString("%1 篇笔记").arg(count) + (scope == "stars" ? "    ·    根据内容与更新时间推荐" : "")
            : QString("%1   /   %2 篇匹配").arg(name).arg(count);
    setToolTip(title + "   " + subtitle);
    update();
}
void LibraryHeading::paintEvent(QPaintEvent *) {
    if (stars.size() != size())
        stars = Art::sky(size(), 35);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
    p.setClipPath(clip);
    p.drawPixmap(0, 0, stars);
    const auto color = Art::accent(topic);
    const QPointF center(width() * .825, height() * .64);
    const double r = qMin(height() * .63, width() * .114);
    Art::glow(p, center, r * 3.2, Art::alpha(color, 121));
    p.save();
    p.translate(center);
    p.rotate(-15);
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 4; i++) {
        double a = r * (1.56 + i * .64);
        p.setPen(QPen(Art::alpha(color, 110 - 18 * i), 1));
        p.drawEllipse(QPointF(), a, a * .27);
    }
    p.restore();
    if (topic < 0)
        Art::blackHole(p, center - QPointF(0, 17), r * .63, 0, .15, .72);
    else
        Art::planet(p, center, r, topic);
    QLinearGradient shade(0, 0, width() * .76, 0);
    shade.setColorAt(0, QColor("#141a37"));
    shade.setColorAt(.56, QColor(16, 24, 52, 214));
    shade.setColorAt(1, Qt::transparent);
    p.fillRect(rect(), shade);
    const int limit = int(width() * .65) - 26;
    p.translate(0, (height() - 122) / 2);
    plain(p, {23, height() < 100 ? 20 : 14, limit, 22},
          topic < 0 ? "G A L A X Y    /    L I B R A R Y"
                    : QString("P L A N E T    /    %1").arg(topic + 1, 2, 10, QChar('0')),
          Art::font(12, QFont::DemiBold, true), color);
    plain(p, {22, 39, limit, 40}, title, Art::font(width() < 640 ? 20 : 24, QFont::DemiBold),
          QColor("#f8f9ff"));
    plain(p, {23, height() < 100 ? 77 : 82, limit, 24}, subtitle, Art::font(13), QColor("#c4d0ed"));
    p.resetTransform();
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor("#303959"));
    p.drawPath(clip);
}

class QuickShelf::Tile final : public QPushButton {
public:
    int topic = 0;
    QString title, caption;
    Tile() {
        setCursor(Qt::PointingHandCursor);
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFixedHeight(68);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool on = underMouse() || hasFocus();
        p.setBrush(on ? QColor("#1b2541") : QColor("#10172b"));
        p.setPen(on ? Art::alpha(Art::accent(topic), 167) : QColor("#242e49"));
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 13, 13);
        Art::planet(p, QPointF(33, 34), 13, topic);
        plain(p, {61, 9, width() - 93, 26}, title, Art::font(14, QFont::DemiBold), QColor("#ecf1ff"));
        plain(p, {61, 34, width() - 85, 24}, caption, Art::font(12), QColor("#a3b3d2"));
        Art::glyph(p, {double(width() - 28), 25, 16, 16}, Art::Forward,
                   on ? QColor("#ffffff") : QColor("#7f90b0"));
    }
};

QuickShelf::QuickShelf() {
    setObjectName("shelf");
    setFixedHeight(135);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(27, 9, 27, 17);
    layout->setSpacing(6);
    auto *row = new QHBoxLayout;
    heading = new QLabel;
    heading->setObjectName("shelfTitle");
    row->addWidget(heading);
    row->addStretch();
    seeMore = new QPushButton("查看全部  →");
    seeMore->setObjectName("link");
    seeMore->setCursor(Qt::PointingHandCursor);
    row->addWidget(seeMore);
    connect(seeMore, &QPushButton::clicked, this, [this] {
        if (more)
            more(history ? "recent" : "all");
    });
    layout->addLayout(row);
    auto *tilesLayout = new QHBoxLayout;
    tilesLayout->setSpacing(14);
    layout->addLayout(tilesLayout);
    for (int i = 0; i < 4; ++i) {
        auto *tile = new Tile;
        tiles << tile;
        tilesLayout->addWidget(tile, 1);
        connect(tile, &QPushButton::clicked, this, [this, i] {
            if (i < ids.size() && resume)
                resume(ids[i]);
        });
    }
    hide();
}
void QuickShelf::setNotes(const Library &lib, const ReadingState &state) {
    Query q;
    q.scope = "recent";
    auto results = searchNotes(lib, state, q);
    history = !results.isEmpty();
    if (!history) {
        q.scope = "all";
        q.order = SortOrder::Updated;
        results = searchNotes(lib, state, q);
    }
    ids.clear();
    heading->setText(history ? "继续阅读" : "最近更新");
    for (int i = 0; i < qMin(tiles.size(), results.size()); ++i) {
        const int id = results.at(i).id;
        ids << id;
        const auto &n = lib.notes.at(id);
        auto *t = tiles[i];
        t->topic = n.topic;
        t->title = n.title;
        const auto pct = qRound(state.positions.value(n.rel) * 100);
        t->caption = topics().at(n.topic).shortName + "    ·    " +
                     (history && pct > 0 ? QString("读到 %1%").arg(pct) : n.date());
        t->setAccessibleName(t->title);
        t->setToolTip(n.rel);
        t->update();
    }
    arrange();
    setVisible(!ids.isEmpty());
}
void QuickShelf::arrange() {
    const int maxTiles = width() >= 1560 ? 4 : width() >= 1000 ? 3 : 2;
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setVisible(i < ids.size() && i < maxTiles);
}
void QuickShelf::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    layout()->setContentsMargins(27, height() < 120 ? 2 : 9, 27, height() < 120 ? 6 : 17);
    layout()->setSpacing(height() < 120 ? 1 : 6);
    arrange();
}
