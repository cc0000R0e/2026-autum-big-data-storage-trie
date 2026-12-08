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
  // TODO(Task 3): 尝试推进一次，再筛选 global_epoch - retired_epoch >= 2 的条目。
  // 推进失败也要检查已有安全条目；在锁内移出，锁外执行回调，返回本次回收数量。
  throw NotImplementedException("EpochManager::TryReclaim is not implemented.");
}

}  // namespace trie
