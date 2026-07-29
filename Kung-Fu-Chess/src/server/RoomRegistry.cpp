#include "server/RoomRegistry.h"

RoomRegistry::RoomRegistry(size_t partition_count, BoardFactory board_factory,
                            long long move_ms_per_cell)
    : board_factory_(std::move(board_factory)), move_ms_per_cell_(move_ms_per_cell) {
    partitions_.reserve(partition_count);
    for (size_t i = 0; i < partition_count; ++i) {
        partitions_.push_back(std::make_unique<Partition>());
    }
}

size_t RoomRegistry::partition_for(const std::string& room_id) const {
    return std::hash<std::string>{}(room_id) % partitions_.size();
}

GameRoom& RoomRegistry::get_or_create(const std::string& room_id) {
    Partition& partition = *partitions_[partition_for(room_id)];
    std::lock_guard<std::mutex> lock(partition.mutex);
    auto it = partition.rooms.find(room_id);
    if (it == partition.rooms.end()) {
        it = partition.rooms.emplace(room_id, std::make_unique<GameRoom>(board_factory_(), move_ms_per_cell_)).first;
    }
    return *it->second;
}

GameRoom* RoomRegistry::find(const std::string& room_id) const {
    Partition& partition = *partitions_[partition_for(room_id)];
    std::lock_guard<std::mutex> lock(partition.mutex);
    auto it = partition.rooms.find(room_id);
    return it == partition.rooms.end() ? nullptr : it->second.get();
}

std::vector<RoomRegistry::Entry> RoomRegistry::rooms_in_partition(size_t partition_index) const {
    Partition& partition = *partitions_[partition_index];
    std::lock_guard<std::mutex> lock(partition.mutex);
    std::vector<Entry> entries;
    entries.reserve(partition.rooms.size());
    for (const auto& [room_id, room] : partition.rooms) {
        entries.push_back(Entry{ room_id, room.get() });
    }
    return entries;
}

size_t RoomRegistry::partition_count() const {
    return partitions_.size();
}

size_t RoomRegistry::size() const {
    size_t total = 0;
    for (const auto& partition : partitions_) {
        std::lock_guard<std::mutex> lock(partition->mutex);
        total += partition->rooms.size();
    }
    return total;
}
