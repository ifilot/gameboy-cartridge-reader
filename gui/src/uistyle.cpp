/****************************************************************************
 *                                                                          *
 *   GBCR                                                                   *
 *   Copyright (C) 2021 Ivo Filot <ivo@ivofilot.nl>                         *
 *                                                                          *
 *   This program is free software: you can redistribute it and/or modify   *
 *   it under the terms of the GNU Lesser General Public License as         *
 *   published by the Free Software Foundation, either version 3 of the     *
 *   License, or (at your option) any later version.                        *
 *                                                                          *
 *   This program is distributed in the hope that it will be useful,        *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of         *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the          *
 *   GNU General Public License for more details.                           *
 *                                                                          *
 *   You should have received a copy of the GNU General Public license      *
 *   along with this program.  If not, see <https://www.gnu.org/licenses/>. *
 *                                                                          *
 ****************************************************************************/

#include "uistyle.h"
#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QXmlStreamReader>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace ui {
namespace {
/** @brief Linear blend of two colours; t = 0 gives a, t = 1 gives b. */
QColor mix(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t));
}
bool dark(const QPalette& palette) { return palette.color(QPalette::Window).lightness() < 128; }

/** @brief Resource file of each glyph; all come from Lucide (img/icons/LICENSE). Dot is drawn directly. */
const char* source(Glyph glyph)
{
    switch (glyph) {
    case Glyph::Refresh: return "refresh-cw";
    case Glyph::Plug: return "plug";
    case Glyph::Unplug: return "unplug";
    case Glyph::Search: return "scan-search";
    case Glyph::Download: return "download";
    case Glyph::Upload: return "upload";
    case Glyph::Save: return "save";
    case Glyph::Folder: return "folder-open";
    case Glyph::Bolt: return "zap";
    case Glyph::Stop: return "circle-stop";
    case Glyph::Cartridge: return "card-sim";
    case Glyph::Chip: return "microchip";
    case Glyph::Usb: return "usb";
    case Glyph::Transfer: return "arrow-right-left";
    case Glyph::Info: return "info";
    case Glyph::Camera: return "camera";
    case Glyph::Terminal: return "square-terminal";
    case Glyph::Power: return "power";
    case Glyph::CheckCircle: return "circle-check";
    case Glyph::CrossCircle: return "circle-x";
    case Glyph::Clock: return "clock";
    case Glyph::Minus: return "circle-minus";
    case Glyph::Dot: break;
    }
    return nullptr;
}

/** @brief Reads the numbers, flags and commands of SVG path and point-list attributes. */
class Tokens {
public:
    explicit Tokens(QStringView text) : text_(text) {}
    /** @brief Skip separators; true while unread text remains. */
    bool more() { skip(); return pos_ < text_.size(); }
    /** @brief True when the next token starts a number (an implicitly repeated command). */
    bool number_next() { return more() && (text_[pos_].isDigit() || text_[pos_] == u'-' || text_[pos_] == u'+' || text_[pos_] == u'.'); }
    /** @brief Next character, consumed; only call after more(). */
    QChar take() { return text_[pos_++]; }
    /** @brief Next number; sets failed() instead of reading past malformed text. */
    qreal number()
    {
        if (!number_next()) { failed_ = true; return 0; }
        const auto start = pos_;
        if (text_[pos_] == u'-' || text_[pos_] == u'+') ++pos_;
        bool dot = false;
        while (pos_ < text_.size() && (text_[pos_].isDigit() || (text_[pos_] == u'.' && !dot))) dot |= text_[pos_++] == u'.';
        if (pos_ < text_.size() && (text_[pos_] == u'e' || text_[pos_] == u'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == u'-' || text_[pos_] == u'+')) ++pos_;
            while (pos_ < text_.size() && text_[pos_].isDigit()) ++pos_;
        }
        bool ok = false;
        const qreal value = text_.mid(start, pos_ - start).toDouble(&ok);
        failed_ |= !ok;
        return value;
    }
    QPointF point() { const qreal x = number(); return { x, number() }; }
    /** @brief Arc flags may be written without separators ("0 01 2"), so read exactly one digit. */
    bool flag()
    {
        if (!more() || (text_[pos_] != u'0' && text_[pos_] != u'1')) { failed_ = true; return false; }
        return text_[pos_++] == u'1';
    }
    bool failed() const { return failed_; }
private:
    void skip() { while (pos_ < text_.size() && (text_[pos_].isSpace() || text_[pos_] == u',')) ++pos_; }
    QStringView text_;
    qsizetype pos_ = 0;
    bool failed_ = false;
};

/** @brief Append an SVG elliptical arc as cubic Béziers (SVG 1.1 appendix F.6.5). */
void arc_to(QPainterPath& path, QPointF from, qreal rx, qreal ry, qreal rotation, bool large, bool sweep, QPointF to)
{
    if (from == to) return;
    rx = std::abs(rx); ry = std::abs(ry);
    if (rx == 0 || ry == 0) { path.lineTo(to); return; }
    const qreal phi = qDegreesToRadians(rotation), cos_phi = std::cos(phi), sin_phi = std::sin(phi);
    const qreal dx = (from.x() - to.x()) / 2, dy = (from.y() - to.y()) / 2;
    const qreal x1 = cos_phi * dx + sin_phi * dy, y1 = -sin_phi * dx + cos_phi * dy;
    const qreal lambda = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry);
    if (lambda > 1) { rx *= std::sqrt(lambda); ry *= std::sqrt(lambda); }
    const qreal numerator = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1;
    const qreal denominator = rx * rx * y1 * y1 + ry * ry * x1 * x1;
    const qreal coefficient = (large == sweep ? -1 : 1) * std::sqrt(std::max<qreal>(0, numerator / denominator));
    const qreal cx1 = coefficient * rx * y1 / ry, cy1 = -coefficient * ry * x1 / rx;
    const qreal cx = cos_phi * cx1 - sin_phi * cy1 + (from.x() + to.x()) / 2;
    const qreal cy = sin_phi * cx1 + cos_phi * cy1 + (from.y() + to.y()) / 2;
    auto angle = [](qreal ux, qreal uy, qreal vx, qreal vy) { return std::atan2(ux * vy - uy * vx, ux * vx + uy * vy); };
    const qreal ux = (x1 - cx1) / rx, uy = (y1 - cy1) / ry, vx = (-x1 - cx1) / rx, vy = (-y1 - cy1) / ry;
    const qreal theta = angle(1, 0, ux, uy);
    qreal delta = angle(ux, uy, vx, vy);
    if (!sweep && delta > 0) delta -= 2 * M_PI;
    if (sweep && delta < 0) delta += 2 * M_PI;
    const int segments = std::max(1, int(std::ceil(std::abs(delta) / (M_PI / 2) - 1e-9)));
    const qreal step = delta / segments, k = 4.0 / 3.0 * std::tan(step / 4);
    auto at = [&](qreal t) { return QPointF(cx + rx * std::cos(t) * cos_phi - ry * std::sin(t) * sin_phi,
                                            cy + rx * std::cos(t) * sin_phi + ry * std::sin(t) * cos_phi); };
    auto tangent = [&](qreal t) { return QPointF(-rx * std::sin(t) * cos_phi - ry * std::cos(t) * sin_phi,
                                                 -rx * std::sin(t) * sin_phi + ry * std::cos(t) * cos_phi); };
    for (int i = 0; i < segments; ++i) {
        const qreal t1 = theta + i * step, t2 = t1 + step;
        path.cubicTo(at(t1) + k * tangent(t1), at(t2) - k * tangent(t2), i + 1 == segments ? to : at(t2));
    }
}

/** @brief Convert SVG path data into a painter path; stops at the first malformed command. */
QPainterPath parse_path(QStringView data)
{
    QPainterPath path;
    Tokens tokens(data);
    QPointF current, start, control;
    QChar command, previous;
    while (tokens.more() && !tokens.failed()) {
        if (!tokens.number_next()) command = tokens.take();
        else if (command.isNull() || command.toUpper() == u'Z') break;
        const bool relative = command.isLower();
        const QPointF base = relative ? current : QPointF();
        const QChar upper = command.toUpper();
        switch (upper.unicode()) {
        case 'M': current = start = base + tokens.point(); path.moveTo(current); command = relative ? u'l' : u'L'; break;
        case 'L': current = base + tokens.point(); path.lineTo(current); break;
        case 'H': current.setX((relative ? current.x() : 0) + tokens.number()); path.lineTo(current); break;
        case 'V': current.setY((relative ? current.y() : 0) + tokens.number()); path.lineTo(current); break;
        case 'C': case 'S': {
            const QPointF first = upper == u'C' ? base + tokens.point()
                : (previous == u'C' || previous == u'S') ? 2 * current - control : current;
            control = base + tokens.point();
            current = base + tokens.point();
            path.cubicTo(first, control, current);
            break;
        }
        case 'Q': case 'T':
            control = upper == u'Q' ? base + tokens.point() : (previous == u'Q' || previous == u'T') ? 2 * current - control : current;
            current = base + tokens.point();
            path.quadTo(control, current);
            break;
        case 'A': {
            const qreal rx = tokens.number(), ry = tokens.number(), rotation = tokens.number();
            const bool large = tokens.flag(), sweep = tokens.flag();
            const QPointF to = base + tokens.point();
            if (!tokens.failed()) arc_to(path, current, rx, ry, rotation, large, sweep, to);
            current = to;
            break;
        }
        case 'Z': path.closeSubpath(); current = start; break;
        default: return path;
        }
        previous = upper == u'M' ? u'L' : upper;
    }
    return path;
}

/** @brief Read one Lucide icon into one painter path per element, in document order. */
QList<QPainterPath> load(const QString& name)
{
    QList<QPainterPath> parts;
    QFile file(QStringLiteral(":/assets/img/icons/%1.svg").arg(name));
    if (!file.open(QIODevice::ReadOnly)) { qWarning() << "Missing icon" << name; return parts; }
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement()) continue;
        const auto tag = xml.name();
        const auto attributes = xml.attributes(); // owns the text that the views below point into
        auto value = [&](const char* key) { return attributes.value(QLatin1String(key)).toDouble(); };
        QPainterPath part;
        if (tag == u"path") part = parse_path(attributes.value(QLatin1String("d")));
        else if (tag == u"circle") part.addEllipse(QPointF(value("cx"), value("cy")), value("r"), value("r"));
        else if (tag == u"ellipse") part.addEllipse(QPointF(value("cx"), value("cy")), value("rx"), value("ry"));
        else if (tag == u"line") { part.moveTo(value("x1"), value("y1")); part.lineTo(value("x2"), value("y2")); }
        else if (tag == u"rect") {
            const qreal rx = value("rx"), ry = attributes.hasAttribute(QLatin1String("ry")) ? value("ry") : rx;
            part.addRoundedRect(QRectF(value("x"), value("y"), value("width"), value("height")), rx, ry);
        } else if (tag == u"polyline" || tag == u"polygon") {
            Tokens points(attributes.value(QLatin1String("points")));
            part.moveTo(points.point());
            while (points.number_next() && !points.failed()) part.lineTo(points.point());
            if (tag == u"polygon") part.closeSubpath();
        }
        if (!part.isEmpty()) parts.append(part);
    }
    if (xml.hasError()) qWarning() << "Unreadable icon" << name << xml.errorString();
    return parts;
}

/** @brief Draw one glyph on a 24 x 24 canvas with the painter's current pen. */
void draw(QPainter& p, Glyph glyph, const QColor& ink)
{
    static QHash<int, QList<QPainterPath>> cache;
    if (glyph == Glyph::Dot) {
        p.setPen(Qt::NoPen); p.setBrush(ink);
        p.drawEllipse(QPointF(12, 12), 5, 5);
        return;
    }
    auto found = cache.find(int(glyph));
    if (found == cache.end()) found = cache.insert(int(glyph), load(QString::fromLatin1(source(glyph))));
    // Status marks fill their outer circle and draw the symbol in white: easier to read at 16 px.
    const bool badge = glyph == Glyph::CheckCircle || glyph == Glyph::CrossCircle;
    for (qsizetype i = 0; i < found->size(); ++i) {
        if (badge && i == 0) {
            p.setBrush(ink);
        } else if (badge) {
            QPen pen = p.pen(); pen.setColor(Qt::white); pen.setWidthF(2.25); p.setPen(pen);
            p.setBrush(Qt::NoBrush);
        }
        p.drawPath(found->at(i));
    }
}

/** @brief Paints a glyph on demand at the requested size, mode and device-pixel ratio. */
class GlyphEngine final : public QIconEngine {
public:
    GlyphEngine(Glyph glyph, Tone tone) : glyph_(glyph), tone_(tone) {}
    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State) override
    {
        const auto palette = QApplication::palette();
        QColor ink = colour(tone_);
        if (mode == QIcon::Disabled) {
            if (tone_ == Tone::Text) ink = palette.color(QPalette::Disabled, QPalette::WindowText);
            else ink.setAlphaF(0.4f);
        }
        const qreal side = std::min(rect.width(), rect.height());
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->translate(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0);
        painter->scale(side / 24.0, side / 24.0);
        painter->setPen(QPen(ink, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        draw(*painter, glyph_, ink);
        painter->restore();
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1.0); }
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override
    {
        QImage image(size * scale, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        image.setDevicePixelRatio(scale);
        QPainter painter(&image);
        paint(&painter, QRect(QPoint(), size), mode, state);
        painter.end();
        return QPixmap::fromImage(std::move(image));
    }
    QSize actualSize(const QSize& size, QIcon::Mode, QIcon::State) override { return size; }
    QIconEngine* clone() const override { return new GlyphEngine(*this); }
    QString key() const override { return QStringLiteral("gbcr-glyph"); }
    bool isNull() override { return false; }
private:
    Glyph glyph_;
    Tone tone_;
};
}

QColor colour(Tone tone)
{
    const auto palette = QApplication::palette();
    const bool night = dark(palette);
    switch (tone) {
    case Tone::Good: return night ? QColor(0x5c, 0xcb, 0x7f) : QColor(0x1e, 0x8e, 0x4a);
    case Tone::Bad: return night ? QColor(0xff, 0x7b, 0x72) : QColor(0xc9, 0x3c, 0x37);
    case Tone::Warning: return night ? QColor(0xe3, 0xb3, 0x41) : QColor(0xc2, 0x7c, 0x0e);
    case Tone::Muted: return mix(palette.color(QPalette::WindowText), palette.color(QPalette::Window), 0.45);
    case Tone::Text: break;
    }
    return palette.color(QPalette::WindowText);
}

QIcon icon(Glyph glyph, Tone tone) { return QIcon(new GlyphEngine(glyph, tone)); }

QPixmap cartridge_art(const QSize& size, qreal scale)
{
    // Drawn on a 58 x 66 canvas: a 54 x 62 shell (the classic 57 x 65 mm handheld cartridge) plus room for a shadow.
    constexpr qreal canvas_w = 58, canvas_h = 66;
    QImage image(size * scale, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(scale);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal unit = std::min(size.width() / canvas_w, size.height() / canvas_h);
    p.translate((size.width() - canvas_w * unit) / 2, (size.height() - canvas_h * unit) / 2);
    p.scale(unit, unit);

    // Text as a path centred on `centre`, so it scales with the drawing; angle rotates it (degrees, clockwise).
    auto text = [](const QString& string, qreal height, QPointF centre, qreal angle = 0, bool italic = false, bool bold = true) {
        QFont font = QApplication::font();
        font.setBold(bold);
        font.setItalic(italic);
        font.setPixelSize(40);
        QPainterPath path;
        path.addText(0, 0, font, string);
        const QRectF bounds = path.boundingRect();
        const qreal k = height / bounds.height();
        QTransform place;
        place.translate(centre.x(), centre.y());
        place.rotate(angle);
        place.scale(k, k);
        place.translate(-bounds.center().x(), -bounds.center().y());
        return place.map(path);
    };
    const QColor shade(0x80, 0x7e, 0x88), shine(255, 255, 255, 165);
    // Sunken detail, lit from the upper left: the hole's upper-left inner wall is in shadow and
    // its lower-right inner wall catches the light, both drawn inside the shape's outline.
    // `steps` > 1 builds each wall from translucent layers, so it fades into the floor instead of ending in a hard edge.
    auto inset = [&](const QPainterPath& path, const QBrush& floor, qreal depth = 1, int steps = 1, qreal strength = 1) {
        p.save();
        p.setPen(Qt::NoPen);
        if (steps <= 1) {
            p.setBrush(shade);
            p.drawPath(path);
            p.setBrush(floor);
            p.drawPath(path.intersected(path.translated(0.45 * depth, 0.5 * depth)));
            p.setBrush(shine);
            p.drawPath(path.subtracted(path.translated(-0.3 * depth, -0.3 * depth)));
        } else {
            // Each layer covers a slightly wider band along a wall, so the bands stack up darkest
            // (or lightest) at the edge and fade towards the middle of the floor.
            p.setBrush(floor);
            p.drawPath(path);
            p.setBrush(shade);
            p.setOpacity(strength / steps * 1.6);
            for (int i = 1; i <= steps; ++i) {
                const qreal o = depth * i / steps;
                p.drawPath(path.subtracted(path.translated(0.45 * o, 0.5 * o)));
            }
            p.setBrush(shine);
            p.setOpacity(strength / steps * 1.4);
            for (int i = 1; i <= steps; ++i) {
                const qreal o = 0.65 * depth * i / steps;
                p.drawPath(path.subtracted(path.translated(-o, -o)));
            }
        }
        p.restore();
    };
    auto groove = [&](QPointF from, QPointF to) {
        p.setPen(QPen(shade, 0.5)); p.drawLine(from, to);
        p.setPen(QPen(shine, 0.4)); p.drawLine(from + QPointF(0, 0.5), to + QPointF(0, 0.5));
    };

    // Shell outline: the top-right corner steps down, as on the real cartridge.
    const qreal left = 2, right = 56, top = 1, bottom = 63, step_x = 50.5, step_y = 3.4, r = 1.2;
    QPainterPath shell;
    shell.moveTo(left + r, top);
    shell.lineTo(step_x - 0.6, top);
    shell.quadTo(step_x, top, step_x, top + 0.6);
    shell.lineTo(step_x, step_y);
    shell.lineTo(right - r, step_y);
    shell.quadTo(right, step_y, right, step_y + r);
    shell.lineTo(right, bottom - r);
    shell.quadTo(right, bottom, right - r, bottom);
    shell.lineTo(left + r, bottom);
    shell.quadTo(left, bottom, left, bottom - r);
    shell.lineTo(left, top + r);
    shell.quadTo(left, top, left + r, top);
    shell.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 45));
    p.drawPath(shell.translated(0.5, 1.3));
    QLinearGradient body(left, top, right, bottom);
    body.setColorAt(0, QColor(0xc8, 0xc6, 0xcc));
    body.setColorAt(1, QColor(0xab, 0xa9, 0xb0));
    p.setBrush(body);
    p.setPen(QPen(QColor(0x74, 0x72, 0x7b), 0.6));
    p.drawPath(shell);
    p.setPen(QPen(QColor(255, 255, 255, 110), 0.5));
    p.drawLine(QPointF(left + r, top + 0.55), QPointF(step_x - 0.6, top + 0.55));
    p.drawLine(QPointF(left + 0.55, top + r), QPointF(left + 0.55, bottom - r));

    // Grip ridges cut into both side edges near the top.
    for (int i = 0; i < 4; ++i) {
        groove(QPointF(left + 0.3, 3.4 + i * 1.6), QPointF(left + 4.2, 3.4 + i * 1.6));
        groove(QPointF(right - 4.2, 5.6 + i * 1.6), QPointF(right - 0.3, 5.6 + i * 1.6));
    }

    // Stadium-shaped recess across the top, with "GAME" stamped into its floor.
    QPainterPath plate;
    plate.addRoundedRect(QRectF(7.5, 2.4, 42, 10.6), 5.3, 5.3);
    QLinearGradient plate_face(0, 2.4, 0, 13);
    plate_face.setColorAt(0, QColor(0xb1, 0xaf, 0xb6));
    plate_face.setColorAt(1, QColor(0xc2, 0xc0, 0xc6));
    inset(plate, plate_face, 1.6, 8, 0.75);
    inset(text(QStringLiteral("GAME"), 3.4, QPointF(28.5, 7.7)), QColor(0xa9, 0xa7, 0xaf), 0.55);

    // Label recess: a sunken, nearly square window below the plate.
    QPainterPath recess;
    recess.addRoundedRect(QRectF(6.5, 15.2, 45, 40), 1.4, 1.4);
    inset(recess, QColor(0xa4, 0xa2, 0xaa));

    // Label: light side bands (rotated mark and "THIS SIDE OUT") framing the artwork.
    const QRectF label(7.6, 16.3, 42.8, 37.8);
    QPainterPath label_shape;
    label_shape.addRoundedRect(label, 0.8, 0.8);
    p.save();
    p.setClipPath(label_shape);
    p.fillRect(label, QColor(0xe9, 0xe9, 0xec));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x1d, 0x23, 0x4f));
    p.drawPath(text(QStringLiteral("GAME"), 3.0, QPointF(label.left() + 2.6, label.bottom() - 7.5), -90, true));
    p.setBrush(QColor(0x45, 0x45, 0x4d));
    p.drawPath(text(QStringLiteral("THIS SIDE OUT"), 1.5, QPointF(label.right() - 2.6, label.center().y()), 90, false));
    const QRectF art(label.left() + 5.2, label.top() + 1.6, label.width() - 10.4, label.height() - 3.2);
    QLinearGradient panel(art.topLeft(), art.bottomRight());
    panel.setColorAt(0, QColor(0x3c, 0x4c, 0x74));
    panel.setColorAt(1, QColor(0x1c, 0x24, 0x3a));
    p.setBrush(panel);
    p.drawRect(art);
    const QColor stripes[] = { QColor(0xe8, 0x4d, 0x6a), QColor(0xf2, 0xa5, 0x41), QColor(0x3f, 0xa8, 0x9d) };
    for (int i = 0; i < 3; ++i) p.fillRect(QRectF(art.left(), art.bottom() - 5.2 + i * 1.4, art.width(), 0.9), stripes[i]);
    p.restore();

    // Artwork: chip mark and title.
    const QColor light(0xe6, 0xea, 0xf3);
    p.save();
    p.translate(art.center().x() - 6.5, art.top() + 5);
    p.scale(13 / 24.0, 13 / 24.0);
    p.setPen(QPen(light, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    draw(p, Glyph::Chip, light);
    p.restore();
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawPath(text(QStringLiteral("FLASH"), 3.2, QPointF(art.center().x(), art.top() + 23.5)));

    // Sunken insertion arrow under the label, and the ledge along the bottom edge.
    QPainterPath arrow;
    arrow.moveTo(25.4, 56.6); arrow.lineTo(32.6, 56.6); arrow.lineTo(29, 60.4); arrow.closeSubpath();
    inset(arrow, QColor(0xae, 0xac, 0xb3), 0.8);
    groove(QPointF(left + 0.8, 61.6), QPointF(right - 0.8, 61.6));
    p.end();
    return QPixmap::fromImage(std::move(image));
}

void mute(QLabel* label, bool smaller)
{
    auto palette = label->palette();
    palette.setColor(QPalette::WindowText, colour(Tone::Muted));
    label->setPalette(palette);
    if (smaller) {
        auto font = label->font();
        font.setPointSizeF(font.pointSizeF() - 1);
        label->setFont(font);
    }
}

Card::Card(Glyph glyph, const QString& title, QWidget* parent) : QFrame(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(12);
    auto* heading = new QHBoxLayout;
    heading->setSpacing(8);
    auto* mark = new QLabel;
    mark->setPixmap(icon(glyph).pixmap(QSize(18, 18), devicePixelRatioF()));
    auto* text = new QLabel(title);
    auto font = text->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() + 1);
    text->setFont(font);
    heading->addWidget(mark);
    heading->addWidget(text, 1);
    layout->addLayout(heading);
    body_ = new QVBoxLayout;
    body_->setSpacing(8);
    layout->addLayout(body_, 1);
}

void Card::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto& colours = palette();
    painter.setPen(QPen(mix(colours.color(QPalette::Window), colours.color(QPalette::WindowText), 0.14), 1));
    painter.setBrush(dark(colours) ? colours.color(QPalette::Window).lighter(118) : colours.color(QPalette::Base));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
}
}
