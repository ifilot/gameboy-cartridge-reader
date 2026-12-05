#ifndef GAMEBOYCAMERA_H
#define GAMEBOYCAMERA_H
#include <QWidget>
#include <QByteArray>
#include <QImage>
#include <QVector>
#include <array>
#include <cstdint>
class QPushButton;
class QGridLayout;
class QListWidget;

/*
 * Implementation data can be found here:
 * http://www.devrs.com/gb/files/gbcam.txt
 */

/**
 * @brief The GameboyCamera class
 *
 * Handles image extraction from gameboy camera save files
 */
class GameboyCamera : public QWidget
{
    Q_OBJECT

private:
    QByteArray camera_data;             // raw gameboy camera save data
    QPushButton *button_store_images;   // button to store images

    QVector<QByteArray> image_data_large;   // container holding raw image data (indices)
    QVector<QByteArray> image_data_small;   // container holding thumbnail data (indices)

    QGridLayout* picture_layout;            // layout holding pictures

    QListWidget *list_palettes;

    inline static constexpr std::array<uint8_t, 60> color_templates = {
        0x9b,0xbc,0x0f,0x8b,0xac,0x0f,0x30,0x62,0x30,0x0f,0x38,0x0f,
        0xf8,0xe8,0xc8,0xd8,0x90,0x48,0xa8,0x28,0x20,0x30,0x18,0x50,
        0xd8,0xd8,0xc0,0xc8,0xb0,0x70,0xb0,0x50,0x10,0x00,0x00,0x00,
        0xf8,0xd8,0xb0,0x78,0xc0,0x78,0x68,0x88,0x40,0x58,0x38,0x20,
        0xff,0xff,0xff,0xa9,0xa9,0xa9,0x54,0x54,0x54,0x00,0x00,0x00
    };

public:
    /** @brief Extract 30 photos and thumbnails from a complete camera save.
     * @param[in] _camera_data Exactly 131072 bytes, copied into this viewer.
     * @param[in] parent Optional widget owner.
     * Throws std::runtime_error for an invalid file length.
     */
    explicit GameboyCamera(const QByteArray& _camera_data, QWidget *parent = nullptr);
private:
    /** @brief Decode one photo's tile data into palette indices.
     * @param[in] image_id Photo index, 0..29.
     */
    void extract_image(unsigned int image_id);
    /** @brief Render a full-size photo with the selected four-color palette.
     * @param[in] image_id Photo index, 0..29.
     * @param[in] palette_id Palette index, 0..4.
     * @return A 128 by 112 pixel RGB image.
     */
    QImage colorize_image(unsigned int image_id, unsigned int palette_id = 0);
    /** @brief Render one thumbnail.
     * @param[in] image_id Photo index, 0..29.
     * @param[in] palette_id Palette index, 0..4.
     * @return A 32 by 32 pixel RGB image.
     */
    QImage colorize_image_small(unsigned int image_id, unsigned int palette_id = 0);
    /** @brief Render the four palette swatches.
     * @param[in] palette_id Palette index, 0..4.
     * @return A 128 by 32 pixel preview.
     */
    QImage create_color_palette(unsigned int palette_id);
    /** @brief Export one image set, asking before replacing existing files.
     * @param[in] folder Existing output directory selected by the user.
     * @param[in] thumbnails True for thumbnails, false for full-size photos.
     * @return Number written, or -1 on cancellation/failure; No skips an existing file.
     */
    int export_images(const QString& folder, bool thumbnails);
private slots:
    /** @brief Refresh photo previews; ignore an absent/invalid selection.
     * @param[in] palette_id Selected palette index, or -1 for no current row.
     */
    void update_color_images(int palette_id);
    /** @brief Choose an export directory and optionally include thumbnails. */
    void save_images();
};
#endif
