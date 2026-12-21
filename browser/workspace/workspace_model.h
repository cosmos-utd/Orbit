// Copyright 2026 The Orbit Authors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef ORBIT_BROWSER_WORKSPACE_WORKSPACE_MODEL_H_
#define ORBIT_BROWSER_WORKSPACE_WORKSPACE_MODEL_H_

// Orbit's workspace organisation model: Spaces, pinned/today sections,
// folders, split groups, Favorites and the archive.
//
// The model knows nothing about live tabs. A Tab item holds a saved URL and
// title. The Chromium integration layer (WorkspaceService) maps items to live
// WebContents, so items can exist unloaded. This mirrors the separation seen
// in the reference browser's persisted state (REVERSE_ENGINEERING.md §3).
//
// The model is plain C++20 with no Chromium dependencies, so it can be unit
// tested without a Chromium checkout (tools/test_model.sh). Errors are return
// values; no exceptions are used.

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace orbit {

using Clock = std::chrono::system_clock;

struct ItemId {
  uint64_t value = 0;
  friend auto operator<=>(const ItemId&, const ItemId&) = default;
};
struct SpaceId {
  uint64_t value = 0;
  friend auto operator<=>(const SpaceId&, const SpaceId&) = default;
};

enum class Section { kPinned, kToday };

enum class ItemKind { kTab, kFolder, kSplit };

enum class SplitOrientation { kHorizontal, kVertical };

// Where an item lives. Exactly one of `favorites` or `space` applies.
struct Location {
  bool favorites = false;
  SpaceId space;
  Section section = Section::kToday;
  std::optional<ItemId> parent;  // Folder or split. Absent means top level.
  friend bool operator==(const Location&, const Location&) = default;
};

struct Item {
  ItemId id;
  ItemKind kind = ItemKind::kTab;
  Location location;
  std::string title;  // Tab: saved title. Folder: name. Split: unused.
  std::string url;    // Tab only: saved (pinned) URL.
  Clock::time_point last_active{};
  // Folder and split only. Ordered.
  std::vector<ItemId> children;
  // Split only: one fraction per child, summing to 1.
  std::vector<double> fractions;
  SplitOrientation orientation = SplitOrientation::kHorizontal;
  std::optional<ItemId> focused_pane;  // Split only.
};

struct Space {
  SpaceId id;
  std::string title;
  std::string icon;  // Emoji or symbol name.
  std::vector<ItemId> pinned;  // Top-level items, ordered.
  std::vector<ItemId> today;   // Top-level items, ordered.
};

struct ArchivedTab {
  std::string url;
  std::string title;
  Location from;  // Where it was. Used by restore if that place still exists.
  Clock::time_point archived_at{};
};

class WorkspaceModel {
 public:
  // Orbit design choice: Arc's pane limit is unverified (ROADMAP known unknowns).
  static constexpr size_t kMaxSplitPanes = 4;

  WorkspaceModel();

  // Spaces.
  SpaceId AddSpace(std::string title, std::string icon = {});
  // Archives every tab in the Space and removes it. Refuses to remove the last
  // Space.
  bool RemoveSpace(SpaceId space, Clock::time_point now);
  const std::vector<SpaceId>& space_order() const { return space_order_; }
  const Space* GetSpace(SpaceId space) const;

  // Items. `parent` must be a folder in the same Space and section (pinned
  // only). Index defaults to the end. Return nullopt if the location is
  // invalid.
  std::optional<ItemId> AddTab(const Location& at,
                               std::string url,
                               std::string title,
                               std::optional<size_t> index = std::nullopt);
  std::optional<ItemId> AddFolder(const Location& at,
                                  std::string title,
                                  std::optional<size_t> index = std::nullopt);
  const Item* Get(ItemId id) const;
  // Children of a container: a Space section, Favorites, or a folder/split.
  const std::vector<ItemId>* ChildrenAt(const Location& at) const;

  // Moves an item (and its subtree) to `to` at `index` (end by default).
  // Fails if this would put a folder inside itself, a folder in Today or
  // Favorites, or a non-tab into Favorites.
  bool Move(ItemId id, const Location& to,
            std::optional<size_t> index = std::nullopt);
  // Convenience: move to the end of the pinned section / the top of Today.
  bool Pin(ItemId id);
  bool Unpin(ItemId id);

  // Records navigation in a tab without changing its saved (pinned) URL.
  bool MarkActive(ItemId id, Clock::time_point now);

  // Split groups. All panes must be top-level tabs in the same section. The
  // split takes the position of the first pane. Fractions start equal.
  std::optional<ItemId> CreateSplit(const std::vector<ItemId>& panes,
                                    SplitOrientation orientation =
                                        SplitOrientation::kHorizontal);
  // Moves a pane out of its split, placing it right after the split. A split
  // left with one pane dissolves into that tab.
  bool SeparateFromSplit(ItemId pane);
  bool SetSplitFractions(ItemId split, std::vector<double> fractions);

  // Archive ("closing" a tab). Archiving a folder or split archives every tab
  // inside it. Returns the number of tabs archived.
  size_t Archive(ItemId id, Clock::time_point now);
  // Restores the most recently archived tab to its old location if that still
  // exists, otherwise to the top of Today in the first Space.
  std::optional<ItemId> RestoreLastArchived();
  const std::vector<ArchivedTab>& archive() const { return archive_; }

  // Archives every Today item in the Space ("Clear Today").
  size_t ClearToday(SpaceId space, Clock::time_point now);
  // Archives Today tabs whose last activity is older than `max_idle`. Splits
  // go when all their panes are idle. Pinned items are never auto-archived.
  size_t AutoArchive(Clock::time_point now, Clock::duration max_idle);

  // Checks every structural invariant. Used by tests and debug builds.
  bool CheckInvariants(std::string* error = nullptr) const;

 private:
  Item* GetMutable(ItemId id);
  Space* GetSpaceMutable(SpaceId space);
  std::vector<ItemId>* ContainerAt(const Location& at);
  bool IsValidDestination(const Item& item, const Location& to) const;
  bool IsAncestor(ItemId maybe_ancestor, ItemId id) const;
  void Detach(ItemId id);
  void Insert(ItemId id, const Location& to, std::optional<size_t> index);
  void SetLocationRecursive(ItemId id, const Location& to);
  void Erase(ItemId id);  // Removes the subtree without archiving.
  void ArchiveTabs(ItemId id, Clock::time_point now, size_t* count);
  void DissolveIfSingle(ItemId split);
  bool CheckContainer(const std::vector<ItemId>& children,
                      const Location& loc,
                      std::set<ItemId>& seen,
                      std::string& error) const;
  ItemId NextItemId() { return ItemId{next_item_++}; }

  uint64_t next_item_ = 1;
  uint64_t next_space_ = 1;
  std::map<ItemId, Item> items_;
  std::map<SpaceId, Space> spaces_;
  std::vector<SpaceId> space_order_;
  std::vector<ItemId> favorites_;
  std::vector<ArchivedTab> archive_;
};

}  // namespace orbit

#endif  // ORBIT_BROWSER_WORKSPACE_WORKSPACE_MODEL_H_
