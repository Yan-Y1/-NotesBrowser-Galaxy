#include "art.h"
#include <cmath>

namespace Art {
QColor alpha(QColor c, int opacity) {
    c.setAlpha(qBound(0, opacity, 255));
    return c;
}

QColor accent(int topic) {
    // Stable IDs, even for vaults where some topics have no notes.
    static const QColor palette[] = {"#53ecdc", "#ad94ff", "#7bb5ff", "#ff8ebb", "#ffbb67", "#5cf5b4",
                                     "#7ed7ff", "#b398ff", "#4bd5ff", "#ff9b6a", "#ff9df2"};
    return topic < 0 ? QColor("#abb6ff") : palette[topic % 11];
}
QFont font(int px, int weight, bool mono) {
    QFont f(mono ? "Consolas" : "Microsoft YaHei UI");
    f.setPixelSize(px);
    f.setWeight(weight);
    return f;
}

void glyph(QPainter &p, QRectF rect, Glyph symbol, QColor color) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width() / 24., rect.height() / 24.);
    p.setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    auto line = [&](double x, double y, double x2, double y2) { p.drawLine(QLineF(x, y, x2, y2)); };
    auto path = [&](std::initializer_list<QPointF> vertices) {
        QPainterPath a;
        auto it = vertices.begin();
        a.moveTo(*it++);
        for (; it != vertices.end(); ++it)
            a.lineTo(*it);
        p.drawPath(a);
    };
    auto dot = [&](double x, double y, double r) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(x, y), r, r);
        p.restore();
    };
    auto ring = [&](double x, double y, double r) { p.drawEllipse(QPointF(x, y), r, r); };
    switch (symbol) {
    case Orbit:
        p.translate(12, 12);
        p.rotate(-32);
        p.drawEllipse(QPointF(), 11, 4);
        p.drawEllipse(QPointF(), 4, 10);
        dot(0, 0, 2.3);
        dot(9, -2, 1.8);
        break;
    case Books:
        p.drawRoundedRect(QRectF(3, 4, 4, 16), 1, 1);
        p.drawRoundedRect(QRectF(8, 4, 4, 16), 1, 1);
        path({{13, 6}, {17, 5}, {21, 19}, {17, 20}, {13, 6}});
        line(3, 8, 7, 8);
        line(8, 16, 12, 16);
        break;
    case Saved:
    case Bookmark: {
        QPainterPath a;
        a.moveTo(5, 20.5);
        a.lineTo(5, 5);
        a.quadTo(5, 3, 7, 3);
        a.lineTo(17, 3);
        a.quadTo(19, 3, 19, 5);
        a.lineTo(19, 20.5);
        a.lineTo(12, 16);
        a.closeSubpath();
        if (symbol == Saved)
            p.setBrush(color);
        p.drawPath(a);
        break;
    }
    case Clock:
        ring(12, 12, 9);
        path({{12, 7}, {12, 12}, {16, 14}});
        break;
    case Star:
        path({{12, 2},
              {15, 8.5},
              {22, 9.5},
              {17, 14.5},
              {18, 21},
              {12, 18},
              {6, 21},
              {7, 14.5},
              {2, 9.5},
              {9, 8.5},
              {12, 2}});
        break;
    case Folder:
        path({{2, 6}, {2, 19}, {22, 19}, {22, 7}, {11, 7}, {9, 4}, {2, 4}, {2, 6}});
        line(2, 10, 22, 10);
        break;
    case Refresh:
        p.drawArc(QRectF(3.5, 3.5, 17, 17), -35 * 16, -300 * 16);
        path({{15, 9}, {20, 9}, {20, 4}});
        break;
    case Sliders:
        line(3, 7, 6, 7);
        line(11, 7, 21, 7);
        ring(8.5, 7, 2.5);
        line(3, 17, 13, 17);
        line(18, 17, 21, 17);
        ring(15.5, 17, 2.5);
        break;
    case Search:
        ring(10.5, 10.5, 7.2);
        line(16, 16, 21, 21);
        break;
    case ZoomIn:
        line(12, 5, 12, 19);
        line(5, 12, 19, 12);
        break;
    case ZoomOut:
    case Hide:
        line(5, 12, 19, 12);
        break;
    case Target:
        ring(12, 12, 7);
        dot(12, 12, 1.9);
        line(12, 2, 12, 5);
        line(12, 19, 12, 22);
        line(2, 12, 5, 12);
        line(19, 12, 22, 12);
        break;
    case Play:
        path({{7, 4}, {20, 12}, {7, 20}, {7, 4}});
        break;
    case Pause:
        p.setPen(QPen(color, 2.8, Qt::SolidLine, Qt::RoundCap));
        line(8, 5, 8, 19);
        line(16, 5, 16, 19);
        break;
    case Back:
        path({{15, 5}, {8, 12}, {15, 19}});
        break;
    case Forward:
        path({{9, 5}, {16, 12}, {9, 19}});
        break;
    case Up:
        path({{5, 15}, {12, 8}, {19, 15}});
        break;
    case Down:
        path({{5, 9}, {12, 16}, {19, 9}});
        break;
    case Close:
        line(5, 5, 19, 19);
        line(5, 19, 19, 5);
        break;
    case Grid:
        for (int i : {3, 14})
            for (int j : {3, 14})
                p.drawRoundedRect(QRectF(i, j, 7, 7), 1.5, 1.5);
        break;
    case Rows:
        for (int i : {5, 12, 19}) {
            dot(4, i, 1.3);
            line(9, i, 21, i);
        }
        break;
    case Expand:
    case Shrink:
        p.translate(12, 12);
        for (int i = 0; i < 4; ++i) {
            if (symbol == Expand)
                path({{3, -9}, {9, -9}, {9, -3}});
            else
                path({{3, -9}, {3, -3}, {9, -3}});
            p.rotate(90);
        }
        break;
    case Open:
        line(11, 13, 21, 3);
        path({{14, 3}, {21, 3}, {21, 10}});
        path({{10, 5}, {4, 5}, {4, 20}, {19, 20}, {19, 14}});
        break;
    case Obsidian:
        path({{13, 2}, {5, 8}, {3, 16}, {9, 21}, {18, 19}, {21, 12}, {13, 2}, {11, 12}, {9, 21}});
        line(11, 12, 18, 19);
        break;
    case Copy:
        p.drawRoundedRect(QRectF(8, 8, 12, 13), 2, 2);
        path({{15, 5}, {15, 3}, {3, 3}, {3, 16}, {5, 16}});
        break;
    case More:
        for (int x : {5, 12, 19})
            dot(x, 12, 1.6);
        break;
    case Maximize:
        p.drawRoundedRect(QRectF(5, 5, 14, 14), 1.5, 1.5);
        break;
    case Restore:
        p.drawRoundedRect(QRectF(4, 8, 12, 12), 1, 1);
        path({{8, 7}, {8, 4}, {20, 4}, {20, 16}, {17, 16}});
        break;
    case Eye:
        p.drawEllipse(QPointF(12, 12), 10, 6);
        dot(12, 12, 3);
        break;
    case Clear:
        ring(12, 12, 9);
        line(9, 9, 15, 15);
        line(15, 9, 9, 15);
        break;
    case Home:
        path({{3, 11}, {12, 3}, {21, 11}, {19, 11}, {19, 20}, {5, 20}, {5, 11}, {3, 11}});
        break;
    case Text:
        path({{4, 6}, {4, 4}, {20, 4}, {20, 6}});
        line(12, 4, 12, 20);
        line(9, 20, 15, 20);
        break;
    case Check:
        path({{4, 12}, {10, 18}, {20, 6}});
        break;
    case Sort:
        line(4, 6, 20, 6);
        line(4, 12, 15, 12);
        line(4, 18, 10, 18);
        break;
    case Menu:
        for (int y : {5, 12, 19})
            line(3, y, 21, y);
        break;
    }
    p.restore();
}

QIcon icon(Glyph symbol, QColor color) {
    QPixmap pix(48, 48);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    glyph(p, pix.rect(), symbol, color);
    p.end();
    return QIcon(pix);
}
QIcon logo() {
    QIcon result;
    for (int d : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(d, d);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(d / 40., d / 40.);
        p.translate(20, 20);
        p.rotate(-32);
        QLinearGradient band(-18, -4, 18, 6);
        band.setColorAt(0, QColor("#5ce2ff"));
        band.setColorAt(.45, QColor("#858aff"));
        band.setColorAt(1, QColor("#de90ff"));
        p.setPen(Qt::NoPen);
        p.setBrush(band);
        p.drawEllipse(QPointF(), 12.5, 12.5);
        p.setPen(QPen(QColor("#121537"), 3.5));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(-18, -5, 36, 10), -19 * 16, -144 * 16);
        p.setPen(QPen(band, 2.4));
        p.drawArc(QRectF(-19, -5.5, 38, 11), 36 * 16, -252 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#fff4ff"));
        p.drawEllipse(QPointF(5, -5), 2.3, 2.3);
        p.end();
        result.addPixmap(pm);
    }
    return result;
}
QPushButton *tool(Glyph symbol, const QString &hint, int size) {
    auto *b = new QPushButton(icon(symbol), "");
    b->setObjectName("tool");
    b->setToolTip(hint);
    b->setAccessibleName(hint);
    b->setFixedSize(size, size);
    b->setIconSize(QSize(18, 18));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

void glow(QPainter &p, QPointF point, double radius, QColor color) {
    QRadialGradient g(point, radius);
    g.setColorAt(0, color);
    g.setColorAt(1, alpha(color, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(point, radius, radius);
}

namespace {
double clamp(double x) {
    return qBound(0., x, 1.);
}
double mix(double a, double b, double t) {
    return a + (b - a) * t;
}
double hash(int x, int y) {
    quint32 h = quint32(x) * 0x8da6b343u ^ quint32(y) * 0xd8163841u;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return double(h) / 4294967295.;
}
double noise(double x, double y) {
    const int i = int(std::floor(x)), j = int(std::floor(y));
    double u = x - i, v = y - j;
    u = u * u * (3. - 2. * u);
    v = v * v * (3. - 2. * v);
    return mix(mix(hash(i, j), hash(i + 1, j), u), mix(hash(i, j + 1), hash(i + 1, j + 1), u), v);
}
double cloud(double x, double y, int octaves) {
    double n = 0, w = .53;
    for (int i = 0; i < octaves; ++i) {
        n += noise(x, y) * w;
        const double u = x;
        x = x * 1.69 + y * 1.18;
        y = y * 1.69 - u * 1.18;
        w *= .49;
    }
    return n;
}

// A sphere normal gives each texel a terminator, rim light and a diffuse surface.
// Generate the material once per topic, never once per animation frame.
QImage material(int topic) {
    const int size = 192;
    QImage tex(size, size, QImage::Format_ARGB32_Premultiplied);
    tex.fill(Qt::transparent);
    const auto tint = accent(topic);
    for (int j = 0; j < size; ++j) {
        auto *pixels = reinterpret_cast<QRgb *>(tex.scanLine(j));
        const double y = (j + .5) * 2 / size - 1;
        for (int i = 0; i < size; ++i) {
            const double x = (i + .5) * 2 / size - 1;
            double q = 1 - x * x - y * y;
            if (q <= 0)
                continue;
            double z = std::sqrt(q), u = std::atan2(x, z) * 3.3 + topic * 32., v = std::asin(y) * 3.3;
            double field = cloud(u, v, 5), grain = noise(u * 18, v * 18);
            double relief = cloud(u * .75, v * 3.2 + field * .75, 4);
            if (topic % 3 == 1 || topic % 5 == 0)
                relief = .3 * field + .45 * relief + .25 * std::sin(30 * v + 5 * field + 2 * grain * .3);
            else
                relief = .45 * relief + .55 * clamp((field - .48) * 6.);
            double light = clamp((-.52 * x - .67 * y + .48 * z) * 1.28 + .05);
            double rim = std::pow(1 - z, 2.2);
            double diffuse = (.64 + .73 * relief + .08 * grain) * (.095 + .9 * light);
            const double glint = .5 * std::pow(light, 3) * clamp((field - .3) * 1.8) + rim * .4;
            auto channel = [&](double tone, double amb) {
                return qBound(0, int(amb + tone * (diffuse + rim * 1.17) + glint * 212), 255);
            };
            pixels[i] = qRgb(channel(tint.red(), 4), channel(tint.green(), 6), channel(tint.blue(), 17));
        }
    }
    return tex;
}
} // namespace

void planet(QPainter &p, QPointF pos, double radius, int topic, bool active, double time) {
    static QHash<int, QImage> textures;
    if (!textures.contains(topic))
        textures.insert(topic, material(topic));
    const QColor color = accent(topic);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(pos);
    if (radius > 10)
        glow(p, {}, radius * 2.15, alpha(color, active ? 152 : 85));
    p.rotate(topic % 2 ? -22 : 17);
    const bool rings = topic % 3 == 1;
    auto belt = [&](int arc) {
        p.setBrush(Qt::NoBrush);
        for (int j = 0; j < 7; ++j) {
            const double a = radius * (1.36 + .063 * j), b = a * .208;
            p.setPen(
                QPen(alpha(j == 2 ? QColor("#fafbff") : color, j == 4 ? 35 : 178), qMax(.65, radius * .024)));
            p.drawArc(QRectF(-a, -b, 2 * a, 2 * b), arc * 16, 180 * 16);
        }
    };
    if (rings)
        belt(0);
    p.drawImage(QRectF(-radius, -radius, 2 * radius, 2 * radius), textures[topic]);
    p.setPen(QPen(alpha(color, 155), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QPointF(), radius, radius);
    if (rings)
        belt(180);
    if (active) {
        p.setPen(QPen(alpha(color, 224), 1.5));
        const double d = radius + 7;
        for (int k = 0; k < 4; k++)
            p.drawArc(QRectF(-d, -d, 2 * d, 2 * d), int(16 * (time * 36 + 90 * k)), 46 * 16);
    }
    p.restore();
}

QPixmap sky(QSize size, int seed) {
    // Low-frequency, domain-warped nebula cached across window resizes.
    static QImage dust;
    if (dust.isNull()) {
        const int w = 880, h = 520;
        dust = QImage(w, h, QImage::Format_RGB32);
        for (int j = 0; j < h; ++j) {
            auto *line = reinterpret_cast<QRgb *>(dust.scanLine(j));
            double y = double(j) / h;
            for (int i = 0; i < w; ++i) {
                double x = double(i) / w;
                double ox = x * 5 + .4, oy = y * 3.4 + 12;
                double warp = cloud(ox, oy, 4) - .5;
                double n = cloud(ox * 1.7 + warp, oy * 2.1 + warp * 2, 6);
                double distance = y - .94 + .79 * x + .19 * warp;
                double belt = std::exp(-15 * distance * distance) * (.35 + std::pow(n, 3) * 5);
                double lavender = clamp(x * 1.6 - .4);
                double light = std::exp(-70 * distance * distance) * std::pow(n, 4);
                double strength = belt * (.58 + .33 * std::sin(8 * x + 3)) + .18 * n;
                line[i] = qRgb(qMin(255, int(6 + mix(8, 63, lavender) * strength + light * 60)),
                               qMin(255, int(9 + mix(43, 23, lavender) * strength + light * 82)),
                               qMin(255, int(24 + mix(78, 107, lavender) * strength + light * 120)));
            }
        }
    }
    QPixmap pm(size);
    QPainter p(&pm);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(pm.rect(), dust);
    p.setRenderHint(QPainter::Antialiasing);
    QRandomGenerator rng(1203 + seed);
    for (int i = 0; i < qMin(4600, size.width() * size.height() / 430); ++i) {
        QPointF point(rng.generateDouble() * size.width(), rng.generateDouble() * size.height());
        QColor star = (i % 5 == 0) ? QColor("#ccbeff") : QColor("#c8e0ff");
        if (i % 71 == 0) {
            glow(p, point, 8, alpha(star, 66));
            p.setPen(alpha(star, 130));
            p.drawLine(point - QPointF(3.3, 0), point + QPointF(3.3, 0));
            p.drawLine(point - QPointF(0, 3.3), point + QPointF(0, 3.3));
        }
        p.setPen(QPen(alpha(star, 38 + rng.bounded(155)), i % 9 == 0 ? 1.6 : .96));
        p.drawPoint(point);
    }
    p.end();
    return pm;
}

void blackHole(QPainter &p, QPointF center, double r, double time, double yaw, double pitch) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(center);
    p.rotate(-14 + 4 * std::sin(yaw));
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    glow(p, {}, r * 2.8, QColor(64, 70, 240, 135));
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < 2; i++) {
        if (i == 1) {
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            QRadialGradient sphere(QPointF(), r);
            sphere.setColorAt(0, QColor("#01010a"));
            sphere.setColorAt(.78, QColor("#050419"));
            sphere.setColorAt(.94, QColor("#4329a0"));
            sphere.setColorAt(1, QColor("#dbfaff"));
            p.setBrush(sphere);
            p.setPen(QPen(QColor("#f5ffff"), 1.8));
            p.drawEllipse(QPointF(), r, r);
            p.setBrush(Qt::NoBrush);
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            for (int j = 1; j < 10; j++) {
                p.setPen(QPen(QColor(94, 138, 255, 92 / j), j * 1.7));
                p.drawEllipse(QPointF(), r, r);
            }
        }
        for (int j = 0; j < 54; j++) {
            double t = j / 54.;
            double a = r * (1.06 + t * 1.63);
            double b = a * (.125 + .115 * std::sin(pitch));
            QLinearGradient disk(-a, 0, a, 0);
            int alpha = int((1 - t) * (j % 5 == 0 ? 210 : 95));
            disk.setColorAt(0, QColor(23, 144, 255, alpha));
            disk.setColorAt(.35, QColor(92, 230, 255, alpha));
            disk.setColorAt(.68, QColor(173, 115, 255, alpha));
            disk.setColorAt(1, QColor(255, 97, 198, alpha));
            p.setPen(QPen(QBrush(disk), j % 5 == 0 ? 1.45 : .72));
            p.drawArc(QRectF(-a, -b, 2 * a, 2 * b), i * 180 * 16, 180 * 16);
            double angle = std::fmod(j * 2.4 + time * (1.8 - t), tau);
            if ((angle > 3.14159) == (i == 1)) {
                p.setPen(QPen(QColor(216, 248, 255, 185), 1.8));
                p.drawPoint(QPointF(a * std::cos(angle), -b * std::sin(angle)));
            }
        }
    }
    glow(p, QPointF(-r * 1.12, 0), r * .55, QColor(63, 204, 255, 185));
    glow(p, QPointF(r * 1.13, 0), r * .52, QColor(221, 105, 255, 160));
    p.restore();
}

} // namespace Art
