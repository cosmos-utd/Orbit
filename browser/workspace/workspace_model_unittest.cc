// Copyright 2026 The Orbit Authors
// SPDX-License-Identifier: BSD-3-Clause

#include "orbit/browser/workspace/workspace_model.h"

#include <chrono>
#include <string>
#include <vector>

#if defined(ORBIT_STANDALONE_TEST)
#include "orbit/test/mini_gtest.h"
#else
#include "testing/gtest/include/gtest/gtest.h"
#endif

namespace orbit {
namespace {

using std::chrono::hours;

const Clock::time_point kT0 = Clock::time_point{} + hours(1000);

Location Pinned(SpaceId s, std::optional<ItemId> parent = std::nullopt) {
  return Location{false, s, Section::kPinned, parent};
}
Location Today(SpaceId s, std::optional<ItemId> parent = std::nullopt) {
  return Location{false, s, Section::kToday, parent};
}
Location Favorites() {
  return Location{true, {}, Section::kToday, std::nullopt};
}

std::vector<std::string> Titles(const WorkspaceModel& m, const Location& at) {
  std::vector<std::string> out;
  for (ItemId id : *m.ChildrenAt(at)) {
    out.push_back(m.Get(id)->kind == ItemKind::kSplit ? "<split>"
                                                      : m.Get(id)->title);
  }
  return out;
}

void ExpectValid(const WorkspaceModel& m) {
  std::string error;
  bool ok = m.CheckInvariants(&error);
  EXPECT_TRUE(ok);
  EXPECT_EQ(error, std::string());
}

TEST(WorkspaceModelTest, SpacesHavePinnedAndToday) {
  WorkspaceModel m;
  SpaceId work = m.AddSpace("Work", "briefcase");
  SpaceId home = m.AddSpace("Home");
  EXPECT_EQ(m.space_order().size(), 2u);
  ASSERT_TRUE(m.AddTab(Pinned(work), "https://a.test", "A").has_value());
  ASSERT_TRUE(m.AddTab(Today(home), "https://b.test", "B").has_value());
  EXPECT_EQ(Titles(m, Pinned(work)), std::vector<std::string>{"A"});
  EXPECT_EQ(Titles(m, Today(home)), std::vector<std::string>{"B"});
  EXPECT_TRUE(Titles(m, Today(work)).empty());
  ExpectValid(m);
}

TEST(WorkspaceModelTest, FavoritesAcceptTabsOnly) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  EXPECT_TRUE(m.AddTab(Favorites(), "https://mail.test", "Mail").has_value());
  EXPECT_FALSE(m.AddFolder(Favorites(), "F").has_value());
  auto folder = m.AddFolder(Pinned(s), "F");
  ASSERT_TRUE(folder.has_value());
  EXPECT_FALSE(m.Move(*folder, Favorites()));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, FoldersOnlyInPinnedAndNest) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  EXPECT_FALSE(m.AddFolder(Today(s), "nope").has_value());
  auto outer = m.AddFolder(Pinned(s), "Outer");
  ASSERT_TRUE(outer.has_value());
  auto inner = m.AddFolder(Pinned(s, *outer), "Inner");
  ASSERT_TRUE(inner.has_value());
  auto tab = m.AddTab(Pinned(s, *inner), "https://x.test", "X");
  ASSERT_TRUE(tab.has_value());
  EXPECT_EQ(m.Get(*tab)->location, Pinned(s, *inner));
  // A folder cannot move into itself or its descendants.
  EXPECT_FALSE(m.Move(*outer, Pinned(s, *inner)));
  EXPECT_FALSE(m.Move(*outer, Pinned(s, *outer)));
  // A folder cannot be unpinned into Today.
  EXPECT_FALSE(m.Unpin(*outer));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, MovingFolderToAnotherSpaceMovesSubtree) {
  WorkspaceModel m;
  SpaceId a = m.AddSpace("A");
  SpaceId b = m.AddSpace("B");
  auto folder = *m.AddFolder(Pinned(a), "F");
  auto tab = *m.AddTab(Pinned(a, folder), "https://x.test", "X");
  ASSERT_TRUE(m.Move(folder, Pinned(b)));
  EXPECT_EQ(m.Get(tab)->location, Pinned(b, folder));
  EXPECT_TRUE(m.GetSpace(a)->pinned.empty());
  ExpectValid(m);
}

TEST(WorkspaceModelTest, PinAppendsUnpinGoesToTopOfToday) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto p = *m.AddTab(Pinned(s), "https://p.test", "P");
  ASSERT_TRUE(m.Pin(b));
  EXPECT_EQ(Titles(m, Pinned(s)), (std::vector<std::string>{"P", "B"}));
  ASSERT_TRUE(m.Unpin(p));
  EXPECT_EQ(Titles(m, Today(s)), (std::vector<std::string>{"P", "A"}));
  (void)a;
  ExpectValid(m);
}

TEST(WorkspaceModelTest, ReorderWithinContainer) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Pinned(s), "https://a.test", "A");
  m.AddTab(Pinned(s), "https://b.test", "B");
  m.AddTab(Pinned(s), "https://c.test", "C");
  // Drag A below C (drop index 3 = after the last item).
  ASSERT_TRUE(m.Move(a, Pinned(s), 3));
  EXPECT_EQ(Titles(m, Pinned(s)), (std::vector<std::string>{"B", "C", "A"}));
  ASSERT_TRUE(m.Move(a, Pinned(s), 0));
  EXPECT_EQ(Titles(m, Pinned(s)), (std::vector<std::string>{"A", "B", "C"}));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, SplitTakesFirstPaneSlotWithEqualFractions) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  m.AddTab(Today(s), "https://0.test", "Zero");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  m.AddTab(Today(s), "https://m.test", "Mid");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto split = m.CreateSplit({a, b});
  ASSERT_TRUE(split.has_value());
  EXPECT_EQ(Titles(m, Today(s)),
            (std::vector<std::string>{"Zero", "<split>", "Mid"}));
  const Item* sp = m.Get(*split);
  EXPECT_EQ(sp->children, (std::vector<ItemId>{a, b}));
  EXPECT_EQ(sp->fractions, (std::vector<double>{0.5, 0.5}));
  EXPECT_TRUE(sp->focused_pane == a);
  ExpectValid(m);
}

TEST(WorkspaceModelTest, SplitWhenLaterPaneComesFirstInList) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  m.AddTab(Today(s), "https://x.test", "X");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  // Panes ordered [a, b]: the split goes where `a` was, after B is removed.
  ASSERT_TRUE(m.CreateSplit({a, b}).has_value());
  EXPECT_EQ(Titles(m, Today(s)), (std::vector<std::string>{"X", "<split>"}));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, SplitRules) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto p = *m.AddTab(Pinned(s), "https://p.test", "P");
  auto fav = *m.AddTab(Favorites(), "https://f.test", "F");
  EXPECT_FALSE(m.CreateSplit({a}).has_value());          // too few
  EXPECT_FALSE(m.CreateSplit({a, a}).has_value());       // duplicate
  EXPECT_FALSE(m.CreateSplit({a, p}).has_value());       // different sections
  EXPECT_FALSE(m.CreateSplit({fav, a}).has_value());     // favorites
  std::vector<ItemId> five;
  for (int i = 0; i < 5; ++i) {
    five.push_back(*m.AddTab(Today(s), "https://t.test", "T"));
  }
  EXPECT_FALSE(m.CreateSplit(five).has_value());         // > kMaxSplitPanes
  auto split = *m.CreateSplit({five[0], five[1], five[2], five[3]});
  // A full split rejects another pane.
  EXPECT_FALSE(m.Move(five[4], Today(s, split)));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, SeparateAndDissolve) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto c = *m.AddTab(Today(s), "https://c.test", "C");
  auto split = *m.CreateSplit({a, b, c});
  ASSERT_TRUE(m.SeparateFromSplit(c));
  EXPECT_EQ(m.Get(split)->fractions, (std::vector<double>{0.5, 0.5}));
  EXPECT_EQ(Titles(m, Today(s)), (std::vector<std::string>{"<split>", "C"}));
  // Removing the second-to-last pane dissolves the split in place.
  ASSERT_TRUE(m.SeparateFromSplit(b));
  EXPECT_TRUE(m.Get(split) == nullptr);
  EXPECT_EQ(Titles(m, Today(s)), (std::vector<std::string>{"A", "B", "C"}));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, SplitFractionsNormalise) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto split = *m.CreateSplit({a, b}, SplitOrientation::kVertical);
  EXPECT_FALSE(m.SetSplitFractions(split, {1.0}));
  EXPECT_FALSE(m.SetSplitFractions(split, {1.0, 0.0}));
  ASSERT_TRUE(m.SetSplitFractions(split, {3.0, 1.0}));
  EXPECT_EQ(m.Get(split)->fractions, (std::vector<double>{0.75, 0.25}));
  EXPECT_TRUE(m.Get(split)->orientation == SplitOrientation::kVertical);
  ExpectValid(m);
}

TEST(WorkspaceModelTest, MarkActiveFocusesSplitPane) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto split = *m.CreateSplit({a, b});
  ASSERT_TRUE(m.MarkActive(b, kT0));
  EXPECT_TRUE(m.Get(split)->focused_pane == b);
  EXPECT_TRUE(m.Get(b)->last_active == kT0);
  EXPECT_FALSE(m.MarkActive(split, kT0));  // Splits are not navigable.
}

TEST(WorkspaceModelTest, ArchiveAndRestore) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto folder = *m.AddFolder(Pinned(s), "F");
  auto x = *m.AddTab(Pinned(s, folder), "https://x.test", "X");
  m.AddTab(Today(s), "https://t.test", "T");
  EXPECT_EQ(m.Archive(x, kT0), 1u);
  EXPECT_TRUE(m.Get(folder)->children.empty());
  ASSERT_EQ(m.archive().size(), 1u);
  // Restore puts it back in the folder it came from.
  auto restored = m.RestoreLastArchived();
  ASSERT_TRUE(restored.has_value());
  EXPECT_EQ(m.Get(*restored)->location, Pinned(s, folder));
  EXPECT_EQ(m.Get(*restored)->url, std::string("https://x.test"));
  EXPECT_TRUE(m.archive().empty());
  // Archiving the folder archives its tabs; the folder itself is gone.
  EXPECT_EQ(m.Archive(folder, kT0), 1u);
  EXPECT_TRUE(m.Get(folder) == nullptr);
  // Its old folder no longer exists: restore falls back to the top of Today.
  auto again = *m.RestoreLastArchived();
  EXPECT_EQ(m.Get(again)->location, Today(s));
  EXPECT_EQ(Titles(m, Today(s)), (std::vector<std::string>{"X", "T"}));
  EXPECT_FALSE(m.RestoreLastArchived().has_value());
  ExpectValid(m);
}

TEST(WorkspaceModelTest, ArchivingSplitPaneRemembersSplitLocation) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto a = *m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto split = *m.CreateSplit({a, b});
  EXPECT_EQ(m.Archive(a, kT0), 1u);
  EXPECT_TRUE(m.Get(split) == nullptr);  // Dissolved: one pane left.
  EXPECT_EQ(m.archive().back().from, Today(s));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, ClearTodayKeepsPinned) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  m.AddTab(Pinned(s), "https://p.test", "P");
  m.AddTab(Today(s), "https://a.test", "A");
  auto b = *m.AddTab(Today(s), "https://b.test", "B");
  auto c = *m.AddTab(Today(s), "https://c.test", "C");
  m.CreateSplit({b, c});
  EXPECT_EQ(m.ClearToday(s, kT0), 3u);
  EXPECT_TRUE(m.GetSpace(s)->today.empty());
  EXPECT_EQ(Titles(m, Pinned(s)), std::vector<std::string>{"P"});
  ExpectValid(m);
}

TEST(WorkspaceModelTest, AutoArchiveIdleTodayOnly) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto pinned = *m.AddTab(Pinned(s), "https://p.test", "P");
  auto old_tab = *m.AddTab(Today(s), "https://o.test", "Old");
  auto fresh = *m.AddTab(Today(s), "https://f.test", "Fresh");
  auto s1 = *m.AddTab(Today(s), "https://s1.test", "S1");
  auto s2 = *m.AddTab(Today(s), "https://s2.test", "S2");
  m.CreateSplit({s1, s2});
  m.MarkActive(pinned, kT0 - hours(100));
  m.MarkActive(old_tab, kT0 - hours(13));
  m.MarkActive(fresh, kT0 - hours(1));
  m.MarkActive(s1, kT0 - hours(20));
  m.MarkActive(s2, kT0 - hours(2));  // Keeps the split alive.
  EXPECT_EQ(m.AutoArchive(kT0, hours(12)), 1u);
  EXPECT_EQ(Titles(m, Today(s)),
            (std::vector<std::string>{"Fresh", "<split>"}));
  EXPECT_EQ(Titles(m, Pinned(s)), std::vector<std::string>{"P"});
  ExpectValid(m);
}

TEST(WorkspaceModelTest, RemoveSpaceArchivesAndKeepsLastSpace) {
  WorkspaceModel m;
  SpaceId a = m.AddSpace("A");
  SpaceId b = m.AddSpace("B");
  m.AddTab(Pinned(b), "https://p.test", "P");
  m.AddTab(Today(b), "https://t.test", "T");
  EXPECT_TRUE(m.RemoveSpace(b, kT0));
  EXPECT_EQ(m.archive().size(), 2u);
  EXPECT_TRUE(m.GetSpace(b) == nullptr);
  EXPECT_FALSE(m.RemoveSpace(a, kT0));  // Last Space stays.
  // Restoring a tab from a deleted Space lands in the first Space's Today.
  auto r = *m.RestoreLastArchived();
  EXPECT_EQ(m.Get(r)->location, Today(a));
  ExpectValid(m);
}

TEST(WorkspaceModelTest, RejectsInvalidLocations) {
  WorkspaceModel m;
  SpaceId s = m.AddSpace("S");
  auto tab = *m.AddTab(Today(s), "https://a.test", "A");
  EXPECT_FALSE(m.AddTab(Today(SpaceId{99}), "u", "t").has_value());
  EXPECT_FALSE(m.AddTab(Today(s, tab), "u", "t").has_value());   // tab parent
  EXPECT_FALSE(m.AddTab(Location{true, {}, Section::kToday, tab}, "u", "t")
                   .has_value());
  auto folder = *m.AddFolder(Pinned(s), "F");
  // Parent folder is pinned, so Today+folder is inconsistent.
  EXPECT_FALSE(m.AddTab(Today(s, folder), "u", "t").has_value());
  EXPECT_FALSE(m.Move(ItemId{12345}, Today(s)));
  ExpectValid(m);
}

}  // namespace
}  // namespace orbit
