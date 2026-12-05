#include "gameboydata.h"

GameboyData::GameboyData() {
    this->cartridge_types.resize(0x100, "Unknown");
    this->cartridge_types[0xFC] = "Gameboy Camera";
}

unsigned int GameboyData::get_nr_sectors() const {
    return this->rom_size / 4096;
}

const std::string& GameboyData::get_type(uint8_t type_id) {
    if(type_id >= cartridge_types.size()) {
        throw std::runtime_error((std::string("Invalid id received for cartridge type: ") + std::to_string(type_id)).c_str());
    }
    this->determine_mapper_id(type_id);
    return this->cartridge_types[type_id];
}

const std::string& GameboyData::get_rom_size(uint8_t id) {
    if(id >= rom_sizes.size()) {
        throw std::runtime_error((std::string("Invalid id received for rom size: ") + std::to_string(id)).c_str());
    }
    this->rom_size = this->rom_sizes_nrbytes[id];
    this->nr_banks = this->nr_banks_data[id];
    return this->rom_sizes[id];
}

const std::string& GameboyData::get_ram_size(uint8_t id) const {
    if(id >= ram_sizes.size()) {
        throw std::runtime_error((std::string("Invalid id received for RAM size: ") + std::to_string(id)).c_str());
    }
    return this->ram_sizes[id];
}

unsigned int GameboyData::get_nr_banks(uint8_t id) const {
    if(id >= nr_banks_data.size()) {
        throw std::runtime_error((std::string("Invalid id received for rom size: ") + std::to_string(id)).c_str());
    }
    return this->nr_banks_data[id];
}

void GameboyData::determine_mapper_id(uint8_t type_id) {
    this->mapper_type = 255;
    for(unsigned int i=0; i<this->rom_mapper_types.size(); i++) {
        for(unsigned int j=0; j<this->rom_mapper_types[i].size(); j++) {
            if(this->rom_mapper_types[i][j] == type_id) {
                this->mapper_type = i;
                return;
            }
        }
    }
}
