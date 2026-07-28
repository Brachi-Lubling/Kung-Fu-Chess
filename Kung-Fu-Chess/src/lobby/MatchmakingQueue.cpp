#include "lobby/MatchmakingQueue.h"

#include <cstdlib>

#include "Constants.h"
#include "lobby/RoomCodeGenerator.h"

void MatchmakingQueue::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    clock_ms_ += milliseconds;
}

std::optional<int> MatchmakingQueue::enqueue(int account_id, int rating) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_matches_.count(account_id) > 0) {
        return std::nullopt;
    }
    for (WaitingEntry& entry : waiting_) {
        if (entry.account_id == account_id) {
            entry.enqueued_at_ms = clock_ms_;
            entry.rating = rating;
            return std::nullopt;
        }
    }
    for (auto it = waiting_.begin(); it != waiting_.end(); ++it) {
        if (std::abs(rating - it->rating) <= constants::kMatchmakingRatingBand) {
            const int other_account_id = it->account_id;
            waiting_.erase(it);
            const std::string room_code = RoomCodeGenerator::generate();
            pending_matches_[other_account_id] = Match{ room_code, Color::w };
            pending_matches_[account_id] = Match{ room_code, Color::b };
            return other_account_id;
        }
    }
    waiting_.push_back(WaitingEntry{ account_id, clock_ms_, rating });
    return std::nullopt;
}

std::optional<Match> MatchmakingQueue::poll(int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = pending_matches_.find(account_id);
    if (it == pending_matches_.end()) {
        return std::nullopt;
    }
    Match match = it->second;
    pending_matches_.erase(it);
    return match;
}

bool MatchmakingQueue::cancel(int account_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = waiting_.begin(); it != waiting_.end(); ++it) {
        if (it->account_id == account_id) {
            waiting_.erase(it);
            return true;
        }
    }
    return false;
}

std::optional<long long> MatchmakingQueue::waiting_ms(int account_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const WaitingEntry& entry : waiting_) {
        if (entry.account_id == account_id) {
            return clock_ms_ - entry.enqueued_at_ms;
        }
    }
    return std::nullopt;
}
