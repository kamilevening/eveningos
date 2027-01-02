#include "storage.hpp"

namespace evening::storage {

bool Partition::valid(Size block, Size offset, Size bytes) const {
    return part && block < part->size / part->erase_size &&
           offset <= part->erase_size && bytes <= part->erase_size - offset &&
           offset % unit == 0 && bytes % unit == 0;
}

bool Partition::attach(const char* label) {
    if (!label || !*label) return false;
    const auto* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_LITTLEFS, label);
    if (!p || p->readonly || p->encrypted || p->erase_size != 4096 ||
        p->size < 2 * p->erase_size || p->size % p->erase_size) return false;
    part = p;
    return true;
}

Geometry Partition::geometry() const {
    if (!part) return {};
    return {part->erase_size, part->size / part->erase_size, unit, unit};
}

Result Partition::read(Size block, Size offset, void* dst, Size bytes) {
    if (!dst || !valid(block, offset, bytes)) return Result::io;
    return esp_partition_read(part, block * part->erase_size + offset, dst, bytes)
        == ESP_OK ? Result::ok : Result::io;
}

Result Partition::program(Size block, Size offset, const void* src, Size bytes) {
    if (!src || !valid(block, offset, bytes)) return Result::io;
    return esp_partition_write(part, block * part->erase_size + offset, src, bytes)
        == ESP_OK ? Result::ok : Result::io;
}

Result Partition::erase(Size block) {
    if (!valid(block, 0, 0)) return Result::io;
    return esp_partition_erase_range(part, block * part->erase_size, part->erase_size)
        == ESP_OK ? Result::ok : Result::io;
}

Result Partition::sync() {
    return part ? Result::ok : Result::io;
}

bool Partition::erased() const {
    if (!part) return false;
    unsigned char buffer[512];
    for (Size pos = 0; pos < part->size; pos += sizeof buffer) {
        if (esp_partition_read(part, pos, buffer, sizeof buffer) != ESP_OK) return false;
        for (auto byte : buffer) if (byte != 0xff) return false;
    }
    return true;
}
}
