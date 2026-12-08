#include "epoch.h"

#include <exception>
#include <limits>
#include <utility>

#include "common/exception.h"

namespace trie {

auto EpochManager::Enter() -> Guard {
  const auto thread_id = std::this_thread::get_id();
  std::lock_guard<std::mutex> lock(mutex_);
  auto result = participants_.try_emplace(thread_id, Participant{epoch_, 0});
  ++result.first->second.depth;
  return Guard(this, thread_id);
}

void EpochManager::Exit(std::thread::id thread_id) noexcept {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto it = participants_.find(thread_id);
  if (it == participants_.end()) {
    std::terminate();
  }
  if (--it->second.depth == 0) {
    participants_.erase(it);
  }
}

void EpochManager::Retire(std::function<void()> reclaim) {
  std::lock_guard<std::mutex> lock(mutex_);
  retired_.push_back(Retired{epoch_, std::move(reclaim)});
}

auto EpochManager::TryAdvanceEpoch() -> bool {
  std::lock_guard<std::mutex> lock(mutex_);
  if (epoch_ == std::numeric_limits<uint64_t>::max()) {
    return false;
  }
  for (const auto &entry : participants_) {
    if (entry.second.local_epoch != epoch_) {
      return false;
    }
  }
  ++epoch_;
  return true;
}

auto EpochManager::TryReclaim() -> std::size_t {
  TryAdvanceEpoch();
  std::vector<Retired> ready;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    // 先分配空间，再移动回调，避免分配失败丢失退休条目。
    ready.reserve(retired_.size());
    std::size_t remaining = 0;
    for (std::size_t i = 0; i < retired_.size(); ++i) {
      if (epoch_ - retired_[i].epoch >= 2) {
        ready.push_back(std::move(retired_[i]));
      } else {
        if (remaining != i) {
          retired_[remaining] = std::move(retired_[i]);
        }
        ++remaining;
      }
    }
    retired_.resize(remaining);
  }
  for (auto &entry : ready) {
    entry.reclaim();
  }
  return ready.size();
}

}  // namespace trie
