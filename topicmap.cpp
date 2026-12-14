#include "topicmap.h"
#include <cmath>
#include <algorithm>

namespace {
constexpr int controlsH = 40;
constexpr double startTilt = .72;
} // namespace

TopicMap::TopicMap(QWidget *parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName("知识星图。方向键选择主题，回车打开，空格暂停动效。");
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    controls = new QFrame(this);
    controls->setObjectName("mapControls");
    auto *toolbar = new QHBoxLayout(controls);
    toolbar->setContentsMargins(5, 3, 5, 3);
    toolbar->setSpacing(2);
    minus = Art::tool(Art::ZoomOut, "缩小", 32);
    plus = Art::tool(Art::ZoomIn, "放大", 32);
    reset = Art::tool(Art::Target, "复位视角  ·  R", 32);
    motionButton = Art::tool(Art::Pause, "暂停动效  ·  空格", 32);
    scale = new QLabel("100%");
    scale->setFixedWidth(44);
    scale->setAlignment(Qt::AlignCenter);
    scale->setStyleSheet("color:#d0daf2;font:13px 'Consolas'");
    auto *line = new QFrame;
    line->setFixedSize(1, 16);
    line->setStyleSheet("background:#35425f");
    toolbar->addWidget(minus);
    toolbar->addWidget(scale);
    toolbar->addWidget(plus);
    toolbar->addWidget(line);
    toolbar->addWidget(reset);
    toolbar->addWidget(motionButton);
    controls->setFixedSize(toolbar->sizeHint().width() + 2, controlsH);
    connect(reset, &QPushButton::clicked, this, &TopicMap::resetView);
    connect(minus, &QPushButton::clicked, this, [this] { setZoom(zoom - .1); });
    connect(plus, &QPushButton::clicked, this, [this] { setZoom(zoom + .1); });
    connect(motionButton, &QPushButton::clicked, this, [this] { setPaused(motion); });

    highlights = new QPushButton(Art::icon(Art::Star, QColor("#ffce86")), "重点笔记", this);
    highlights->setObjectName("priority");
    highlights->setCursor(Qt::PointingHandCursor);
    highlights->setToolTip("根据更新时间、内容和主题自动推荐");
    connect(highlights, &QPushButton::clicked, this, [this] {
        if (navigate)
            navigate("stars");
    });
    folder = new QPushButton(Art::icon(Art::Folder), "选择笔记目录", this);
    folder->setCursor(Qt::PointingHandCursor);
    folder->setObjectName("primary");
    connect(folder, &QPushButton::clicked, this, [this] {
        if (chooseFolder)
            chooseFolder();
    });
    setLoading(true);
    frame.setInterval(33);
    connect(&frame, &QTimer::timeout, this, [this] {
        double delta = elapsed.restart() / 1000.;
        if (window()->isMinimized() || !window()->isActiveWindow())
            return;
        phase += qMin(delta, .08);
        update();
    });
}

void TopicMap::setLoading(bool busy) {
    loading = busy;
    controls->setVisible(total > 0);
    highlights->setVisible(stars > 0);
    folder->setVisible(total == 0 && !loading);
    positionControls();
    animate();
    update();
}

void TopicMap::bind(const Library &lib) {
    counts = lib.counts;
    total = lib.notes.size();
    stars = lib.stars;
    examples.clear();
    for (int i = 0; i < counts.size(); ++i)
        examples.append(QString());
    QVector<qint64> dates(counts.size(), 0);
    for (const auto &note : lib.notes) {
        if (note.modified > dates[note.topic]) {
            dates[note.topic] = note.modified;
            examples[note.topic] = note.title;
        }
    }
    highlights->setText(QString(" 重点笔记   %1").arg(stars));
    setHot(none);
    setLoading(false);
    plan();
}

void TopicMap::setZoom(double z) {
    zoom = qBound(.7, z, 1.35);
    scale->setText(QString::number(qRound(zoom * 100)) + "%");
    minus->setEnabled(zoom > .701);
    plus->setEnabled(zoom < 1.349);
    setHot(none);
    plan();
    update();
}

void TopicMap::resetView() {
    yaw = .15;
    pitch = startTilt;
    setZoom(1.);
}

void TopicMap::animate() {
    if (isVisible() && total && motion) {
        elapsed.start();
        frame.start();
    } else
        frame.stop();
}
void TopicMap::setPaused(bool pause) {
    motion = !pause;
    motionButton->setIcon(Art::icon(motion ? Art::Pause : Art::Play));
    motionButton->setToolTip(motion ? "暂停动效  ·  空格" : "继续动效  ·  空格");
    motionButton->setAccessibleName(motionButton->toolTip());
    animate();
    if (motionChanged)
        motionChanged(motion);
}

void TopicMap::showEvent(QShowEvent *) {
    plan();
    animate();
}
void TopicMap::hideEvent(QHideEvent *) {
    frame.stop();
    dragging = false;
    setHot(none);
}
void TopicMap::resizeEvent(QResizeEvent *) {
    positionControls();
    plan();
}
void TopicMap::positionControls() {
    compact = width() < 1100 || height() < 570;
    const int pad = compact ? 20 : 32;
    controls->move(width() - controls->width() - pad, height() - controlsH - 15);
    highlights->adjustSize();
    highlights->move(width() - pad - highlights->width(), pad - 2);
    folder->adjustSize();
    folder->move((width() - folder->width()) / 2, height() / 2 + 32);
}
void TopicMap::setHot(int id) {
    if (hot != id) {
        hot = id;
        update();
    }
    setCursor(dragging ? Qt::ClosedHandCursor : hot != none ? Qt::PointingHandCursor : Qt::OpenHandCursor);
}
void TopicMap::activate(int topic) {
    if (!navigate || topic == none || !total)
        return;
    navigate(topic == core ? QString("all") : topics().at(topic).key);
}
void TopicMap::leaveEvent(QEvent *) {
    setHot(none);
}
void TopicMap::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || !total)
        return;
    origin = last = event->pos();
    dragging = true;
    moved = false;
    pressed = hit(origin);
    setHot(pressed);
}
void TopicMap::mouseMoveEvent(QMouseEvent *event) {
    if (!dragging) {
        setHot(hit(event->pos()));
        return;
    }
    moved |= (event->pos() - origin).manhattanLength() > QApplication::startDragDistance();
    if (!moved)
        return;
    const QPoint d = event->pos() - last;
    last = event->pos();
    yaw -= d.x() * .006;
    pitch = qBound(.34, pitch + d.y() * .005, 1.42);
    setHot(none);
    plan();
    update();
}
void TopicMap::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || !dragging)
        return;
    dragging = false;
    setHot(hit(event->pos()));
    if (!moved && hot == pressed)
        activate(hot);
}
void TopicMap::wheelEvent(QWheelEvent *event) {
    if (!total)
        return;
    setZoom(zoom + event->angleDelta().y() / 1200.);
    event->accept();
}
void TopicMap::keyPressEvent(QKeyEvent *event) {
    if (!total) {
        QWidget::keyPressEvent(event);
        return;
    }
    const int k = event->key();
    if (k == Qt::Key_Space) {
        setPaused(motion);
        return;
    }
    if (k == Qt::Key_R) {
        resetView();
        return;
    }
    if (k == Qt::Key_Return || k == Qt::Key_Enter) {
        activate(hot == none ? core : hot);
        return;
    }
    if (k == Qt::Key_Plus || k == Qt::Key_Equal) {
        setZoom(zoom + .1);
        return;
    }
    if (k == Qt::Key_Minus) {
        setZoom(zoom - .1);
        return;
    }
    if (k == Qt::Key_Left || k == Qt::Key_Right || k == Qt::Key_Down || k == Qt::Key_Up) {
        const int direction = (k == Qt::Key_Right || k == Qt::Key_Down) ? 1 : -1;
        int next = qMax(-1, hot);
        do {
            next = (next + direction + counts.size() + 2) % (counts.size() + 1) - 1;
        } while (next >= 0 && !counts[next]);
        setHot(next);
        return;
    }
    QWidget::keyPressEvent(event);
}

QPointF TopicMap::project(double angle, double distance) const {
    const double y = std::sin(angle) * distance;
    const double scale = 1. / (1 - .2 * y * std::cos(pitch));
    return center +
           QPointF(orbit * distance * std::cos(angle) * scale, vertical * y * std::sin(pitch) * scale);
}

QPointF TopicMap::labelPoint(int topic) const {
    for (const auto &node : nodes)
        if (node.topic == topic)
            return node.label.center();
    return {};
}
int TopicMap::hit(QPointF pt) const {
    for (auto i = nodes.crbegin(); i != nodes.crend(); ++i)
        if (i->label.contains(pt))
            return i->topic;
    for (auto i = nodes.crbegin(); i != nodes.crend(); ++i)
        if (QLineF(pt, i->pos).length() <= qMax(16., i->radius + 4))
            return i->topic;
    return coreRadius && QLineF(pt, center).length() < coreRadius + 3 ? core : none;
}

bool TopicMap::layoutValid() const {
    for (const auto &n : nodes) {
        if (!QRectF(rect()).contains(n.label) || hit(n.label.center()) != n.topic || hit(n.pos) != n.topic)
            return false;
        for (const auto &m : nodes)
            if (n.topic != m.topic && n.label.intersects(m.label))
                return false;
    }
    return nodes.size() == counts.size() - counts.count(0);
}

void TopicMap::plan() {
    nodes.clear();
    coreRadius = 0;
    const int count = counts.size() - counts.count(0);
    if (!count || width() < 400 || height() < 240)
        return;
    center = QPointF(width() * .5, height() * .475);
    const int pad = compact ? 20 : 32;
    const double base = qBound(width() * .29, height() * .53, width() * .354);
    orbit = qMin(width() * .43, base * zoom);
    vertical = qMin(orbit, (height() * .525 - 70) * (1 - .2 * std::cos(pitch)) / std::sin(pitch));
    coreRadius = qMin(qMin(orbit * .163, vertical * .255), 94.);
    const double unit = qBound(12., qMin(base, height() * .59) * .056, 27.);
    for (int i = 0; i < counts.size(); ++i) {
        if (!counts.at(i))
            continue;
        double a = yaw + Art::tau * nodes.size() / count;
        const double z = std::sin(a) * std::cos(pitch);
        const double size = unit * (.95 + .35 * z + .07 * std::log1p(counts[i] / 12.));
        nodes.append({i, project(a, 1), size, z, {}});
    }
    std::sort(nodes.begin(), nodes.end(), [](const Node &a, const Node &b) { return a.depth < b.depth; });

    // Keep hit targets and labels fixed until the camera changes. All planets,
    // the title, the center and every HUD control reserve their own space.
    QVector<QRectF> blocked;
    blocked << QRectF(0, 0, pad + 175, compact ? 74 : 100)
            << QRectF(controls->geometry()).adjusted(-8, -8, 8, 8)
            << QRectF(highlights->geometry()).adjusted(-8, -8, 8, 8)
            << QRectF(0, height() - 58, qMin(390, width() - 265), 58)
            << QRectF(center - QPointF(coreRadius, coreRadius), QSizeF(2 * coreRadius, 2 * coreRadius));
    for (const auto &node : nodes) {
        const double d = node.radius + 4;
        blocked << QRectF(node.pos - QPointF(d, d), QSizeF(2 * d, 2 * d));
    }
    QFontMetrics metrics(Art::font(compact ? 12 : 14, QFont::Medium));
    for (auto &node : nodes) {
        const int caption = metrics.horizontalAdvance(topics().at(node.topic).shortName);
        const double w = qMin(compact ? 148 : 213, caption + (compact ? 45 : 55));
        const double h = compact ? 28 : 32;
        double best = 1e12;
        const double preferred = node.pos.y() < center.y() - .36 * vertical ? -1 : 1;
        auto test = [&](double x, double y, double penalty) {
            QRectF r(qBound(8., x, width() - 8 - w), qBound(8., y, height() - 8 - h), w, h);
            double cost = penalty + QLineF(node.pos, r.center()).length();
            for (const auto &other : blocked) {
                const auto overlap = other.intersected(r);
                if (!overlap.isEmpty())
                    cost += 10000 + overlap.width() * overlap.height();
            }
            if (cost < best) {
                best = cost;
                node.label = r;
            }
        };
        const double x = node.pos.x(), y = node.pos.y(), gap = node.radius + 9;
        for (double dir : {preferred, -preferred}) {
            for (double dx : {0., -.27, .27, -.44, .44}) {
                test(x - w * .5 + dx * w, y + (gap + h * .5) * dir - h * .5,
                     (dir == preferred ? 0 : 18) + std::abs(dx) * 8);
            }
        }
        for (int dy : {0, -1, 1}) {
            test(x + gap, y - h * .5 + dy * h, 32);
            test(x - gap - w, y - h * .5 + dy * h, 32);
        }
        if (best > 10000) {
            for (int j = 8; j <= height() - h - 8; j += 6)
                for (int i = 8; i <= width() - w - 8; i += 8)
                    test(i, j, 65);
        }
        blocked << node.label.adjusted(-4, -4, 4, 4);
    }
}

void TopicMap::paintOrbits(QPainter &p) {
    p.setBrush(Qt::NoBrush);
    for (double r : {.49, .73, 1., 1.055, 1.42}) {
        QPainterPath path;
        for (int j = 0; j <= 160; ++j) {
            auto point = project(Art::tau * j / 160, r);
            if (j == 0)
                path.moveTo(point);
            else
                path.lineTo(point);
        }
        p.setPen(QPen(QColor(128, 164, 252,
                             r == 1  ? 130
                             : r > 1 ? 36
                                     : 60),
                      1.05, r == 1.42 ? Qt::DotLine : Qt::SolidLine));
        p.drawPath(path);
    }
    for (int j = 0; j < 10; ++j) {
        const double r = j % 3 == 0 ? .49 : j % 3 == 1 ? .73 : 1.055;
        const double angle = j * 2.4 + phase * (.20 + .018 * j);
        for (int k = 0; k < 17; ++k) {
            p.setPen(QPen(QColor(134, 220, 255, 215 - 12 * k), 2. - k * .09));
            p.drawLine(project(angle - .008 * k, r), project(angle - .008 * (k + 1), r));
        }
        Art::glow(p, project(angle, r), 7, QColor(126, 211, 255, 175));
    }
    for (const auto &node : nodes)
        if (hot == node.topic) {
            const QColor c = Art::accent(hot);
            p.setPen(QPen(Art::alpha(c, 160), 1.3));
            p.drawLine(center, node.pos);
            Art::glow(p, center + (node.pos - center) * std::fmod(phase * .6, 1.), 9, Art::alpha(c, 225));
        }
    const bool active = hot == core;
    Art::blackHole(p, center, coreRadius * (active ? 1.045 : 1), phase, yaw, pitch);
    if (coreRadius >= 30) {
        p.setFont(Art::font(coreRadius >= 57 ? 14 : 12, QFont::Medium));
        p.setPen(active ? QColor("#96f7ff") : QColor("#f4f4ff"));
        p.drawText(QRectF(center.x() - 45, center.y() - coreRadius * .48, 90, coreRadius * .43),
                   Qt::AlignCenter, "全部笔记");
    }
}

void TopicMap::paintLabels(QPainter &p) {
    for (const auto &node : nodes) {
        const bool active = node.topic == hot;
        Art::planet(p, node.pos, node.radius * (active ? 1.12 : 1), node.topic, active, phase);
    }
    for (const auto &node : nodes) {
        const bool active = hot == node.topic;
        const QColor color = Art::accent(node.topic);
        const QRectF &box = node.label;
        if (QLineF(node.pos, box.center()).length() > node.radius + 34) {
            const QLineF line(node.pos, box.center());
            p.setPen(QPen(Art::alpha(color, 120), .9));
            p.drawLine(line.pointAt(node.radius / line.length()), box.center());
        }
        p.setPen(QPen(Art::alpha(color, active ? 235 : 88), active ? 1.4 : 1));
        p.setBrush(active ? QColor(34, 42, 77, 248) : QColor(10, 16, 37, 224));
        p.drawRoundedRect(box, box.height() * .5, box.height() * .5);
        p.setFont(Art::font(compact ? 12 : 14, QFont::Medium));
        p.setPen(active ? color : QColor("#f2f4ff"));
        p.drawText(box.adjusted(compact ? 10 : 13, 0, -30, 0), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(topics().at(node.topic).shortName, Qt::ElideRight,
                                              int(box.width()) - (compact ? 40 : 43)));
        p.setFont(Art::font(compact ? 12 : 13, QFont::DemiBold, true));
        p.setPen(color);
        p.drawText(box.adjusted(box.width() - 36, 0, -(compact ? 9 : 12), 0),
                   Qt::AlignRight | Qt::AlignVCenter, QString::number(counts.at(node.topic)));
    }
}

void TopicMap::paintInfo(QPainter &p) {
    const int pad = compact ? 20 : 32;
    p.setPen(QColor("#f5f7ff"));
    p.setFont(Art::font(compact ? 21 : 26, QFont::DemiBold));
    p.drawText(pad, pad + 20, "知识星图");
    p.setFont(Art::font(13));
    p.setPen(QColor("#b1bddc"));
    p.drawText(pad, pad + 46, QString("%1 个主题   ·   %2 篇笔记").arg(nodes.size()).arg(total));
    if (hot >= 0 && !dragging) {
        const auto &topic = topics().at(hot);
        p.setPen(Art::accent(hot));
        p.setFont(Art::font(14, QFont::DemiBold));
        p.drawText(pad, height() - 40, topic.name);
        p.setFont(Art::font(12));
        p.setPen(QColor("#ced8f4"));
        p.drawText(pad, height() - 19,
                   p.fontMetrics().elidedText("最近更新   " + examples.at(hot), Qt::ElideRight,
                                              qMin(400, width() - 290)));
    } else {
        p.setPen(QColor("#a2b1d0"));
        p.setFont(Art::font(12));
        p.drawText(pad, height() - 29,
                   hot == core ? "点击中心查看全部笔记"
                               : "拖动旋转     ·     滚轮缩放     ·     选择星球浏览笔记");
    }
}

void TopicMap::paintEvent(QPaintEvent *) {
    if (sky.size() != size())
        sky = Art::sky(size());
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawPixmap(0, 0, sky);
    if (!total) {
        p.setPen(QColor("#f0f2ff"));
        p.setFont(Art::font(22, QFont::DemiBold));
        p.drawText(rect().adjusted(0, 0, 0, -66), Qt::AlignCenter,
                   loading ? "正在整理笔记…" : "还没有可以显示的笔记");
        p.setFont(Art::font(14));
        p.setPen(QColor("#baccec"));
        p.drawText(rect(), Qt::AlignCenter,
                   loading ? "星图会在索引完成后自动显示" : "请选择包含 Markdown、TXT 或 C++ 文件的目录");
        return;
    }
    for (int i = 1; i <= 20; ++i) {
        QPointF pos(width() * std::fmod(i * .618034, 1.), height() * std::fmod(i * .414214, 1.));
        Art::glow(p, pos, 6, QColor(149, 206, 255, int(72 + 68 * std::sin(phase * 1.7 + i))));
    }
    paintOrbits(p);
    paintLabels(p);
    paintInfo(p);
}
