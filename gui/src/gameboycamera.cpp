#include "gameboycamera.h"
#include <QDir>
#include <QScrollArea>
#include <stdexcept>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QFrame>

GameboyCamera::GameboyCamera(const QByteArray& _camera_data, QWidget *parent) : QWidget(parent) {
    if (_camera_data.size() != 131072) throw std::runtime_error("Game Boy Camera saves must contain exactly 131072 bytes.");
    // set window properties
    this->setWindowIcon(QIcon(":/assets/img/logo.ico"));
    this->setWindowTitle("Gameboy Camera Images");

    this->camera_data = _camera_data;

    // build layout
    QHBoxLayout *layout = new QHBoxLayout();
    this->setLayout(layout);
    QWidget* picture_container = new QWidget(this);
    this->picture_layout = new QGridLayout();
    picture_container->setLayout(picture_layout);
    auto* scroll = new QScrollArea;
    scroll->setWidget(picture_container);
    scroll->setWidgetResizable(true);
    layout->addWidget(scroll, 1);
    resize(1100, 700);

    // build user interaction interface
    QWidget* interface_container = new QWidget(this);
    QVBoxLayout* layout_interface = new QVBoxLayout();
    interface_container->setLayout(layout_interface);
    layout->addWidget(interface_container);

    // add color selector
    QLabel *color_scheme_label = new QLabel("Select color palette");
    layout_interface->addWidget(color_scheme_label);

    // add color palettes
    this->list_palettes = new QListWidget();
    for(unsigned int i=0; i<this->color_templates.size() / 12; i++) {
        QImage image_palette = this->create_color_palette(i);
        QListWidgetItem *itm = new QListWidgetItem();
        itm->setIcon(QIcon(QPixmap::fromImage(image_palette)));
        this->list_palettes->addItem(itm);
    }
    this->list_palettes->setIconSize(QSize(32*4,32));
    this->list_palettes->setMaximumWidth(5*32);
    layout_interface->addWidget(this->list_palettes);

    // add store image button
    this->button_store_images = new QPushButton("Save images");
    layout_interface->addWidget(this->button_store_images);

    // add spacer
    QFrame *frame = new QFrame();
    frame->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
    layout_interface->addWidget(frame);

    this->image_data_large.resize(30);
    this->image_data_small.resize(30);

    // put color in Window
    for(unsigned int i=0; i<30; i++) {
        this->extract_image(i);
    }

    for(unsigned int i=0; i<5; i++) {
        for(unsigned int j=0; j<6; j++) {
            QLabel *label = new QLabel();
            picture_layout->addWidget(label, i, j);
            QPixmap pixmap = QPixmap::fromImage(this->colorize_image(i*6+j));
            label->setPixmap(pixmap);
        }
    }

    connect(this->list_palettes, &QListWidget::currentRowChanged, this, &GameboyCamera::update_color_images);
    this->list_palettes->setCurrentRow(0);
    connect(this->button_store_images, &QPushButton::clicked, this, &GameboyCamera::save_images);
}

void GameboyCamera::extract_image(unsigned int image_id) {
    QByteArray image_large(128 * 112, 0x00);
    QByteArray image_small(32 * 32, 0x00);

    // extract image data
    unsigned int pos = (image_id+2) * 0x1000;                             // location of large image data
    const QByteArray lg_data = this->camera_data.mid(pos, 0xe00);         // extract bytes
    const QByteArray sm_data = this->camera_data.mid(pos + 0xe00, 256);   // extract bytes

    // capture large image
    for(unsigned int tile_y=0; tile_y<14; tile_y++) {
        for(unsigned int tile_x=0; tile_x<16; tile_x++) {
            unsigned int tpos = (tile_y * 16 + tile_x) * 16;
            const QByteArray tiledata = lg_data.mid(tpos, 16);
            for(uint8_t y=0; y<8; y++) {
                for(uint8_t x=0; x<8; x++) {
                    uint8_t tx = tile_x * 8 + x;
                    uint8_t ty = tile_y * 8 + y;

                    uint8_t upper = (tiledata[y * 2 + 1] >> (7-x)) & 0x01;
                    uint8_t lower = (tiledata[y * 2] >> (7-x)) & 0x01;

                    uint8_t cidx = (upper << 1) | lower;
                    image_large[ty * 128 + tx] = cidx;
                }
            }
        }
    }
    this->image_data_large[image_id] = image_large;

    // capture small image
    for(unsigned int tile_y=0; tile_y<4; tile_y++) {
        for(unsigned int tile_x=0; tile_x<4; tile_x++) {
            unsigned int tpos = (tile_y * 4 + tile_x) * 16;
            const QByteArray tiledata = sm_data.mid(tpos, 16);
            for(uint8_t y=0; y<8; y++) {
                for(uint8_t x=0; x<8; x++) {
                    uint8_t tx = tile_x * 8 + x;
                    uint8_t ty = tile_y * 8 + y;

                    uint8_t upper = (tiledata[y * 2 + 1] >> (7-x)) & 0x01;
                    uint8_t lower = (tiledata[y * 2] >> (7-x)) & 0x01;

                    uint8_t cidx = (upper << 1) | lower;
                    image_small[ty * 32 + tx] = cidx;
                }
            }
        }
    }
    this->image_data_small[image_id] = image_small;
}

QImage GameboyCamera::colorize_image(unsigned int image_id, unsigned int palette_id) {
    QImage image(128, 112, QImage::Format_RGB32);

    for(int y=0; y<112; y++) {
        for(int x=0; x<128; x++) {
            uint8_t color_id = this->image_data_large[image_id][y * 128 + x];
            QColor color(this->color_templates[12 * palette_id + color_id * 3],
                         this->color_templates[12 * palette_id + color_id * 3 + 1],
                         this->color_templates[12 * palette_id + color_id * 3 + 2]);
            image.setPixelColor(x, y, color);
        }
    }

    return image;
}

QImage GameboyCamera::colorize_image_small(unsigned int image_id, unsigned int palette_id) {
    QImage image(32, 32, QImage::Format_RGB32);

    for(int y=0; y<32; y++) {
        for(int x=0; x<32; x++) {
            uint8_t color_id = this->image_data_small[image_id][y * 32 + x];
            QColor color(this->color_templates[12 * palette_id + color_id * 3],
                         this->color_templates[12 * palette_id + color_id * 3 + 1],
                         this->color_templates[12 * palette_id + color_id * 3 + 2]);
            image.setPixelColor(x, y, color);
        }
    }

    return image;
}

QImage GameboyCamera::create_color_palette(unsigned int palette_id) {
    QImage image(32*4, 32, QImage::Format_RGB32);

    for(unsigned int k=0; k<4; k++) {
        for(unsigned int y=0; y<32; y++) {
            for(unsigned int x=0; x<32; x++) {
                image.setPixelColor(k * 32 + x, y, QColor(this->color_templates[12 * palette_id + k * 3],
                                                          this->color_templates[12 * palette_id + k * 3 + 1],
                                                          this->color_templates[12 * palette_id + k * 3 + 2]));
            }
        }
    }

    return image;
}

void GameboyCamera::update_color_images(int palette_id) {
    if (palette_id < 0 || palette_id >= int(color_templates.size() / 12)) return;
    for(unsigned int i=0; i<5; i++) {
        for(unsigned int j=0; j<6; j++) {
            QPixmap pixmap = QPixmap::fromImage(this->colorize_image(i*6+j, palette_id));
            qobject_cast<QLabel*>(picture_layout->itemAtPosition(i, j)->widget())->setPixmap(pixmap);
        }
    }
}

int GameboyCamera::export_images(const QString& folder, bool thumbnails) {
    bool overwrite_all = false;
    int count = 0;
    const auto palette = unsigned(qMax(0, list_palettes->currentRow()));
    for (unsigned i = 0; i < 30; ++i) {
        const auto filename = QStringLiteral("%1_%2.png").arg(i + 1, 2, 10, QLatin1Char('0'))
            .arg(thumbnails ? "small" : "large");
        const auto target = QDir(folder).filePath(filename);
        if (QFile::exists(target) && !overwrite_all) {
            QMessageBox question(QMessageBox::Question, tr("Replace image?"), tr("%1 already exists. Replace it?").arg(filename),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::YesToAll | QMessageBox::Cancel, this);
            question.setDefaultButton(QMessageBox::No);
            const auto answer = question.exec();
            if (answer == QMessageBox::Cancel) return -1;
            if (answer == QMessageBox::No) continue;
            overwrite_all = answer == QMessageBox::YesToAll;
        }
        const auto image = thumbnails ? colorize_image_small(i, palette) : colorize_image(i, palette);
        QSaveFile file(target);
        if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
            QMessageBox error(QMessageBox::Critical, tr("Export failed"), tr("Could not save %1: %2").arg(target, file.errorString()), QMessageBox::Ok, this);
            error.setTextFormat(Qt::PlainText);
            error.exec();
            return -1;
        }
        ++count;
    }
    return count;
}

void GameboyCamera::save_images() {
    const auto folder = QFileDialog::getExistingDirectory(this, tr("Choose image export folder"));
    if (folder.isEmpty()) return;
    int count = export_images(folder, false);
    if (count < 0) return;
    if (QMessageBox::question(this, tr("Export thumbnails?"), tr("Also export the 32 × 32 pixel thumbnails?")) == QMessageBox::Yes) {
        const int thumbnails = export_images(folder, true);
        if (thumbnails < 0) return;
        count += thumbnails;
    }
    QMessageBox::information(this, tr("Export complete"), tr("Saved %1 images.").arg(count));
}
