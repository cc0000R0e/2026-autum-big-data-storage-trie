#include "trie.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "common/exception.h"
#include "common/move_blocked.h"
#include "common/tracked_value.h"

namespace trie {

template <class T>
auto Trie::Get(std::string_view key) const -> const T * {
  const auto *node = root_.get();
  if (node == nullptr) {
    return nullptr;
  }

  for (const char ch : key) {
    const auto it = node->children_.find(ch);
    if (it == node->children_.end()) {
      return nullptr;
    }
    node = it->second.get();
  }

  const auto *value_node = dynamic_cast<const TrieNodeWithValue<T> *>(node);
  return value_node == nullptr ? nullptr : value_node->value_.get();
}

template <class T>
auto Trie::Put(std::string_view key, std::shared_ptr<T> value) const -> Trie {
  // 记录旧路径；缺失的后缀在回溯时创建，不修改旧版本。
  std::vector<const TrieNode *> path;
  path.reserve(key.size());
  const auto *node = root_.get();
  for (const char ch : key) {
    path.push_back(node);
    if (node != nullptr) {
      const auto it = node->children_.find(ch);
      node = it == node->children_.end() ? nullptr : it->second.get();
    }
  }

  // 替换终点的值和类型，同时保留其子树；空键直接替换根节点。
  std::shared_ptr<const TrieNode> updated =
      node == nullptr ? std::make_shared<TrieNodeWithValue<T>>(std::move(value))
                      : std::make_shared<TrieNodeWithValue<T>>(node->children_, std::move(value));
  for (std::size_t i = key.size(); i > 0; --i) {
    auto parent = path[i - 1] == nullptr ? std::make_shared<TrieNode>() : path[i - 1]->Clone();
    parent->children_[key[i - 1]] = std::move(updated);
    updated = std::move(parent);
  }
  return Trie(std::move(updated));
}

auto Trie::Remove(std::string_view key) const -> Trie {
  std::vector<const TrieNode *> path;
  const auto *node = root_.get();
  if (node == nullptr) {
    return *this;
  }
  for (const char ch : key) {
    const auto it = node->children_.find(ch);
    if (it == node->children_.end()) {
      return *this;
    }
    path.push_back(node);
    node = it->second.get();
  }
  if (!node->is_value_node_) {
    return *this;
  }

  std::shared_ptr<const TrieNode> updated;
  if (!node->children_.empty()) {
    updated = std::make_shared<TrieNode>(node->children_);
  }
  for (std::size_t i = key.size(); i > 0; --i) {
    auto parent = path[i - 1]->Clone();
    if (updated != nullptr) {
      parent->children_[key[i - 1]] = std::move(updated);
    } else {
      parent->children_.erase(key[i - 1]);
    }
    updated = parent->is_value_node_ || !parent->children_.empty() ? std::move(parent) : nullptr;
  }
  return Trie(std::move(updated));
}

// for test
template auto Trie::Get<uint32_t>(std::string_view key) const -> const uint32_t *;
template auto Trie::Get<uint64_t>(std::string_view key) const -> const uint64_t *;
template auto Trie::Get<std::string>(std::string_view key) const -> const std::string *;

using Integer = std::unique_ptr<uint32_t>;
template auto Trie::Get<Integer>(std::string_view key) const -> const Integer *;
template auto Trie::Get<MoveBlocked>(std::string_view key) const -> const MoveBlocked *;
template auto Trie::Get<TrackedPtr>(std::string_view key) const -> const TrackedPtr *;

template auto Trie::Put<uint32_t>(std::string_view, std::shared_ptr<uint32_t>) const -> Trie;
template auto Trie::Put<uint64_t>(std::string_view, std::shared_ptr<uint64_t>) const -> Trie;
template auto Trie::Put<std::string>(std::string_view, std::shared_ptr<std::string>) const -> Trie;
template auto Trie::Put<Integer>(std::string_view, std::shared_ptr<Integer>) const -> Trie;
template auto Trie::Put<MoveBlocked>(std::string_view, std::shared_ptr<MoveBlocked>) const -> Trie;
template auto Trie::Put<TrackedPtr>(std::string_view, std::shared_ptr<TrackedPtr>) const -> Trie;

}  // namespace trie
