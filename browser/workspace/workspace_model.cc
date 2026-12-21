// Copyright 2026 The Orbit Authors
// SPDX-License-Identifier: BSD-3-Clause

#include "orbit/browser/workspace/workspace_model.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace orbit {

namespace {

void EraseValue(std::vector<ItemId>& v, ItemId id) {
  v.erase(std::remove(v.begin(), v.end(), id), v.end());
}

std::vector<double> EqualFractions(size_t n) {
  return std::vector<double>(n, n ? 1.0 / static_cast<double>(n) : 0.0);
}

}  // namespace

WorkspaceModel::WorkspaceModel() = default;

// --- Spaces -----------------------------------------------------------------

SpaceId WorkspaceModel::AddSpace(std::string title, std::string icon) {
  SpaceId id{next_space_++};
  spaces_[id] = Space{id, std::move(title), std::move(icon), {}, {}};
  space_order_.push_back(id);
  return id;
}

bool WorkspaceModel::RemoveSpace(SpaceId space, Clock::time_point now) {
  Space* s = GetSpaceMutable(space);
  if (!s || spaces_.size() <= 1) {
    return false;
  }
  for (ItemId id : std::vector<ItemId>(s->pinned)) {
    Archive(id, now);
  }
  for (ItemId id : std::vector<ItemId>(s->today)) {
    Archive(id, now);
  }
  spaces_.erase(space);
  std::erase(space_order_, space);
  return true;
}

const Space* WorkspaceModel::GetSpace(SpaceId space) const {
  auto it = spaces_.find(space);
  return it == spaces_.end() ? nullptr : &it->second;
}

Space* WorkspaceModel::GetSpaceMutable(SpaceId space) {
  auto it = spaces_.find(space);
  return it == spaces_.end() ? nullptr : &it->second;
}

// --- Lookup -----------------------------------------------------------------

const Item* WorkspaceModel::Get(ItemId id) const {
  auto it = items_.find(id);
  return it == items_.end() ? nullptr : &it->second;
}

Item* WorkspaceModel::GetMutable(ItemId id) {
  auto it = items_.find(id);
  return it == items_.end() ? nullptr : &it->second;
}

const std::vector<ItemId>* WorkspaceModel::ChildrenAt(
    const Location& at) const {
  return const_cast<WorkspaceModel*>(this)->ContainerAt(at);
}

std::vector<ItemId>* WorkspaceModel::ContainerAt(const Location& at) {
  if (at.favorites) {
    return at.parent ? nullptr : &favorites_;
  }
  Space* s = GetSpaceMutable(at.space);
  if (!s) {
    return nullptr;
  }
  if (!at.parent) {
    return at.section == Section::kPinned ? &s->pinned : &s->today;
  }
  Item* parent = GetMutable(*at.parent);
  if (!parent || parent->kind == ItemKind::kTab) {
    return nullptr;
  }
  // The parent must actually live in the Space and section named by `at`.
  if (parent->location.favorites || parent->location.space != at.space ||
      parent->location.section != at.section) {
    return nullptr;
  }
  return &parent->children;
}

bool WorkspaceModel::IsAncestor(ItemId maybe_ancestor, ItemId id) const {
  const Item* item = Get(id);
  while (item && item->location.parent) {
    if (*item->location.parent == maybe_ancestor) {
      return true;
    }
    item = Get(*item->location.parent);
  }
  return false;
}

bool WorkspaceModel::IsValidDestination(const Item& item,
                                        const Location& to) const {
  if (!ChildrenAt(to)) {
    return false;
  }
  if (to.favorites) {
    return item.kind == ItemKind::kTab;
  }
  // Orbit design choice: folders live in the pinned section only.
  if (item.kind == ItemKind::kFolder && to.section != Section::kPinned) {
    return false;
  }
  if (to.parent) {
    if (*to.parent == item.id || IsAncestor(item.id, *to.parent)) {
      return false;
    }
    const Item* parent = Get(*to.parent);
    if (parent->kind == ItemKind::kSplit) {
      if (item.kind != ItemKind::kTab) {
        return false;
      }
      bool already_inside = item.location.parent == to.parent;
      if (!already_inside && parent->children.size() >= kMaxSplitPanes) {
        return false;
      }
    }
  }
  return true;
}

// --- Structural edits -------------------------------------------------------

void WorkspaceModel::Detach(ItemId id) {
  Item* item = GetMutable(id);
  std::vector<ItemId>* container = ContainerAt(item->location);
  if (!container) {
    return;
  }
  auto pos = std::find(container->begin(), container->end(), id);
  if (pos == container->end()) {
    return;
  }
  if (item->location.parent) {
    Item* parent = GetMutable(*item->location.parent);
    if (parent->kind == ItemKind::kSplit) {
      size_t i = static_cast<size_t>(pos - container->begin());
      parent->fractions.erase(parent->fractions.begin() +
                              static_cast<std::ptrdiff_t>(i));
      parent->fractions = EqualFractions(parent->fractions.size());
      if (parent->focused_pane == id) {
        parent->focused_pane.reset();
      }
    }
  }
  container->erase(pos);
}

void WorkspaceModel::SetLocationRecursive(ItemId id, const Location& to) {
  Item* item = GetMutable(id);
  item->location = to;
  Location child_loc = to;
  child_loc.parent = id;
  for (ItemId child : item->children) {
    SetLocationRecursive(child, child_loc);
  }
}

void WorkspaceModel::Insert(ItemId id,
                            const Location& to,
                            std::optional<size_t> index) {
  std::vector<ItemId>* container = ContainerAt(to);
  size_t i = std::min(index.value_or(container->size()), container->size());
  container->insert(container->begin() + static_cast<std::ptrdiff_t>(i), id);
  SetLocationRecursive(id, to);
  if (to.parent) {
    Item* parent = GetMutable(*to.parent);
    if (parent->kind == ItemKind::kSplit) {
      parent->fractions = EqualFractions(parent->children.size());
    }
  }
}

void WorkspaceModel::DissolveIfSingle(ItemId split_id) {
  Item* split = GetMutable(split_id);
  if (!split || split->kind != ItemKind::kSplit) {
    return;
  }
  if (split->children.size() >= 2) {
    return;
  }
  Location where = split->location;
  std::vector<ItemId>* container = ContainerAt(where);
  auto pos = std::find(container->begin(), container->end(), split_id);
  size_t index = static_cast<size_t>(pos - container->begin());
  std::vector<ItemId> remaining = split->children;
  container->erase(pos);
  items_.erase(split_id);
  for (ItemId pane : remaining) {
    Insert(pane, where, index++);
  }
}

std::optional<ItemId> WorkspaceModel::AddTab(const Location& at,
                                             std::string url,
                                             std::string title,
                                             std::optional<size_t> index) {
  Item probe;
  probe.kind = ItemKind::kTab;
  if (!IsValidDestination(probe, at)) {
    return std::nullopt;
  }
  ItemId id = NextItemId();
  Item& item = items_[id];
  item.id = id;
  item.kind = ItemKind::kTab;
  item.url = std::move(url);
  item.title = std::move(title);
  Insert(id, at, index);
  return id;
}

std::optional<ItemId> WorkspaceModel::AddFolder(const Location& at,
                                                std::string title,
                                                std::optional<size_t> index) {
  Item probe;
  probe.kind = ItemKind::kFolder;
  if (!IsValidDestination(probe, at)) {
    return std::nullopt;
  }
  ItemId id = NextItemId();
  Item& item = items_[id];
  item.id = id;
  item.kind = ItemKind::kFolder;
  item.title = std::move(title);
  Insert(id, at, index);
  return id;
}

bool WorkspaceModel::Move(ItemId id,
                          const Location& to,
                          std::optional<size_t> index) {
  Item* item = GetMutable(id);
  if (!item || !IsValidDestination(*item, to)) {
    return false;
  }
  std::optional<ItemId> old_parent = item->location.parent;
  // Moving within the same container: adjust the index for the removal.
  if (index && item->location == to) {
    const std::vector<ItemId>* c = ChildrenAt(to);
    size_t cur = static_cast<size_t>(std::find(c->begin(), c->end(), id) -
                                     c->begin());
    if (cur < *index) {
      --*index;
    }
  }
  Detach(id);
  Insert(id, to, index);
  if (old_parent && old_parent != to.parent) {
    DissolveIfSingle(*old_parent);
  }
  return true;
}

bool WorkspaceModel::Pin(ItemId id) {
  const Item* item = Get(id);
  if (!item || item->location.favorites) {
    return false;
  }
  Location to{false, item->location.space, Section::kPinned, std::nullopt};
  return Move(id, to);
}

bool WorkspaceModel::Unpin(ItemId id) {
  const Item* item = Get(id);
  if (!item || item->location.favorites) {
    return false;
  }
  Location to{false, item->location.space, Section::kToday, std::nullopt};
  return Move(id, to, 0);
}

bool WorkspaceModel::MarkActive(ItemId id, Clock::time_point now) {
  Item* item = GetMutable(id);
  if (!item || item->kind != ItemKind::kTab) {
    return false;
  }
  item->last_active = now;
  if (item->location.parent) {
    Item* parent = GetMutable(*item->location.parent);
    if (parent->kind == ItemKind::kSplit) {
      parent->focused_pane = id;
      parent->last_active = now;
    }
  }
  return true;
}

// --- Split groups -----------------------------------------------------------

std::optional<ItemId> WorkspaceModel::CreateSplit(
    const std::vector<ItemId>& panes,
    SplitOrientation orientation) {
  if (panes.size() < 2 || panes.size() > kMaxSplitPanes) {
    return std::nullopt;
  }
  if (std::set<ItemId>(panes.begin(), panes.end()).size() != panes.size()) {
    return std::nullopt;
  }
  const Item* first = Get(panes[0]);
  if (!first) {
    return std::nullopt;
  }
  Location where = first->location;
  if (where.favorites) {
    return std::nullopt;
  }
  for (ItemId p : panes) {
    const Item* item = Get(p);
    if (!item || item->kind != ItemKind::kTab || !(item->location == where)) {
      return std::nullopt;
    }
  }
  if (where.parent && Get(*where.parent)->kind == ItemKind::kSplit) {
    return std::nullopt;  // No nested splits.
  }
  // The split takes the first pane's slot, counted after the panes are
  // removed from the container.
  const std::vector<ItemId>* c = ChildrenAt(where);
  size_t index = 0;
  for (ItemId sibling : *c) {
    if (sibling == panes[0]) {
      break;
    }
    if (std::find(panes.begin(), panes.end(), sibling) == panes.end()) {
      ++index;
    }
  }

  ItemId id = NextItemId();
  Item& split = items_[id];
  split.id = id;
  split.kind = ItemKind::kSplit;
  split.orientation = orientation;
  for (ItemId p : panes) {
    Detach(p);
  }
  Insert(id, where, index);
  Location inside = where;
  inside.parent = id;
  for (ItemId p : panes) {
    Insert(p, inside, std::nullopt);
  }
  Item* s = GetMutable(id);
  s->focused_pane = panes[0];
  return id;
}

bool WorkspaceModel::SeparateFromSplit(ItemId pane) {
  const Item* item = Get(pane);
  if (!item || !item->location.parent) {
    return false;
  }
  const Item* split = Get(*item->location.parent);
  if (split->kind != ItemKind::kSplit) {
    return false;
  }
  ItemId split_id = split->id;
  Location outside = split->location;
  const std::vector<ItemId>* c = ChildrenAt(outside);
  size_t index = static_cast<size_t>(
      std::find(c->begin(), c->end(), split_id) - c->begin());
  return Move(pane, outside, index + 1);
}

bool WorkspaceModel::SetSplitFractions(ItemId split_id,
                                       std::vector<double> fractions) {
  Item* split = GetMutable(split_id);
  if (!split || split->kind != ItemKind::kSplit ||
      fractions.size() != split->children.size()) {
    return false;
  }
  double sum = 0;
  for (double f : fractions) {
    if (!(f > 0.0)) {
      return false;
    }
    sum += f;
  }
  for (double& f : fractions) {
    f /= sum;
  }
  split->fractions = std::move(fractions);
  return true;
}

// --- Archive ----------------------------------------------------------------

void WorkspaceModel::ArchiveTabs(ItemId id,
                                 Clock::time_point now,
                                 size_t* count) {
  const Item* item = Get(id);
  if (item->kind == ItemKind::kTab) {
    Location from = item->location;
    // A split will not exist after this; remember where the split was.
    if (from.parent && Get(*from.parent)->kind == ItemKind::kSplit) {
      from = Get(*from.parent)->location;
    }
    archive_.push_back(ArchivedTab{item->url, item->title, from, now});
    ++*count;
    return;
  }
  for (ItemId child : std::vector<ItemId>(item->children)) {
    ArchiveTabs(child, now, count);
  }
}

void WorkspaceModel::Erase(ItemId id) {
  Item* item = GetMutable(id);
  for (ItemId child : std::vector<ItemId>(item->children)) {
    Erase(child);
  }
  items_.erase(id);
}

size_t WorkspaceModel::Archive(ItemId id, Clock::time_point now) {
  const Item* item = Get(id);
  if (!item) {
    return 0;
  }
  size_t count = 0;
  ArchiveTabs(id, now, &count);
  std::optional<ItemId> parent = item->location.parent;
  Detach(id);
  Erase(id);
  if (parent) {
    DissolveIfSingle(*parent);
  }
  return count;
}

std::optional<ItemId> WorkspaceModel::RestoreLastArchived() {
  if (archive_.empty()) {
    return std::nullopt;
  }
  ArchivedTab tab = archive_.back();
  Item probe;
  probe.kind = ItemKind::kTab;
  Location to = tab.from;
  std::optional<size_t> index;
  if (!IsValidDestination(probe, to)) {
    if (space_order_.empty()) {
      return std::nullopt;
    }
    to = Location{false, space_order_.front(), Section::kToday, std::nullopt};
    index = 0;
  } else if (!to.favorites && to.section == Section::kToday && !to.parent) {
    index = 0;  // Restored tabs come back at the top of Today.
  }
  archive_.pop_back();
  return AddTab(to, tab.url, tab.title, index);
}

size_t WorkspaceModel::ClearToday(SpaceId space, Clock::time_point now) {
  Space* s = GetSpaceMutable(space);
  if (!s) {
    return 0;
  }
  size_t count = 0;
  for (ItemId id : std::vector<ItemId>(s->today)) {
    count += Archive(id, now);
  }
  return count;
}

size_t WorkspaceModel::AutoArchive(Clock::time_point now,
                                   Clock::duration max_idle) {
  size_t count = 0;
  for (SpaceId sid : space_order_) {
    for (ItemId id : std::vector<ItemId>(spaces_[sid].today)) {
      const Item* item = Get(id);
      bool idle = true;
      if (item->kind == ItemKind::kTab) {
        idle = now - item->last_active > max_idle;
      } else {
        for (ItemId pane : item->children) {
          idle = idle && now - Get(pane)->last_active > max_idle;
        }
      }
      if (idle) {
        count += Archive(id, now);
      }
    }
  }
  return count;
}

// --- Invariants -------------------------------------------------------------

bool WorkspaceModel::CheckContainer(const std::vector<ItemId>& children,
                                    const Location& loc,
                                    std::set<ItemId>& seen,
                                    std::string& error) const {
  for (ItemId id : children) {
    const Item* item = Get(id);
    if (!item) {
      error = "dangling item " + std::to_string(id.value);
      return false;
    }
    if (!seen.insert(id).second) {
      error = "item listed twice " + std::to_string(id.value);
      return false;
    }
    if (!(item->location == loc)) {
      error = "wrong location for " + std::to_string(id.value);
      return false;
    }
    if (loc.favorites && item->kind != ItemKind::kTab) {
      error = "non-tab in favorites";
      return false;
    }
    if (item->kind == ItemKind::kFolder && !loc.favorites &&
        loc.section != Section::kPinned) {
      error = "folder outside pinned";
      return false;
    }
    if (item->kind == ItemKind::kTab && !item->children.empty()) {
      error = "tab with children";
      return false;
    }
    if (item->kind == ItemKind::kSplit) {
      size_t n = item->children.size();
      if (n < 2 || n > kMaxSplitPanes) {
        error = "split with " + std::to_string(n) + " panes";
        return false;
      }
      if (item->fractions.size() != n) {
        error = "split fractions size mismatch";
        return false;
      }
      double sum = 0;
      for (double f : item->fractions) {
        sum += f;
      }
      if (std::abs(sum - 1.0) > 1e-9) {
        error = "split fractions do not sum to 1";
        return false;
      }
      for (ItemId pane : item->children) {
        const Item* p = Get(pane);
        if (!p || p->kind != ItemKind::kTab) {
          error = "split pane is not a tab";
          return false;
        }
      }
    }
    Location child_loc = loc;
    child_loc.parent = id;
    if (!CheckContainer(item->children, child_loc, seen, error)) {
      return false;
    }
  }
  return true;
}

bool WorkspaceModel::CheckInvariants(std::string* error) const {
  std::string local_error;
  std::string& err = error ? *error : local_error;
  std::set<ItemId> seen;
  if (!CheckContainer(favorites_,
                      Location{true, {}, Section::kToday, std::nullopt}, seen,
                      err)) {
    return false;
  }
  for (SpaceId sid : space_order_) {
    const Space& s = spaces_.at(sid);
    if (!CheckContainer(s.pinned,
                        Location{false, sid, Section::kPinned, std::nullopt},
                        seen, err) ||
        !CheckContainer(s.today,
                        Location{false, sid, Section::kToday, std::nullopt},
                        seen, err)) {
      return false;
    }
  }
  if (seen.size() != items_.size()) {
    err = "unreachable items";
    return false;
  }
  if (space_order_.size() != spaces_.size()) {
    err = "space order mismatch";
    return false;
  }
  return true;
}

}  // namespace orbit
