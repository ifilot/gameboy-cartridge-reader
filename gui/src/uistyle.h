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

#ifndef UISTYLE_H
#define UISTYLE_H
#include <QColor>
#include <QFrame>
#include <QIcon>

class QLabel;
class QVBoxLayout;

namespace ui {
/** @brief Line icons drawn in code, so they need no image plugin and stay sharp at any scale. */
enum class Glyph {
    Refresh, Plug, Unplug, Search, Download, Upload, Save, Folder, Bolt, Stop, Cartridge, Chip, Usb, Transfer,
    Info, Camera, Terminal, Power, CheckCircle, CrossCircle, Clock, Minus, Dot
};
/** @brief Semantic colours shared by icons and status text. */
enum class Tone { Text, Good, Bad, Warning, Muted };
/** @brief Resolve a tone against the application palette.
 * @param[in] tone Semantic colour.
 * @return Concrete colour for the current palette.
 */
QColor colour(Tone tone);
/** @brief Make an icon that follows the palette (Tone::Text) or keeps a semantic colour.
 * @param[in] glyph Shape to draw.
 * @param[in] tone Colour of the strokes; disabled icons are always faded.
 * @return Resolution-independent icon.
 */
QIcon icon(Glyph glyph, Tone tone = Tone::Text);
/** @brief De-emphasise secondary text such as captions and help.
 * @param[in,out] label Label to recolour.
 * @param[in] smaller Also reduce the font by one point.
 */
void mute(QLabel* label, bool smaller = false);
/** @brief Draw an unbranded writable cartridge for the flash panel.
 * @param[in] size Logical size to fit; the drawing keeps its own aspect ratio.
 * @param[in] scale Device-pixel ratio of the screen it will be shown on.
 * @return Transparent pixmap with the illustration centred.
 */
QPixmap cartridge_art(const QSize& size, qreal scale);

/** @brief Rounded panel with an icon heading; replaces a group box for top-level sections. */
class Card final : public QFrame {
public:
    /** @brief Build an empty panel.
     * @param[in] glyph Heading icon.
     * @param[in] title Heading text.
     * @param[in] parent Optional widget owner.
     */
    Card(Glyph glyph, const QString& title, QWidget* parent = nullptr);
    /** @brief Layout below the heading for the panel's contents. */
    QVBoxLayout* body() const { return body_; }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    QVBoxLayout* body_;
};
}
#endif
