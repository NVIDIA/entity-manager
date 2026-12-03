// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright (c) 2026 NVIDIA CORPORATION & AFFILIATES

#include "entity_manager/topology_readiness.hpp"

#include <string>
#include <unordered_set>
#include <vector>

#include <gtest/gtest.h>

using topology_readiness::ScanTriggers;
using topology_readiness::Tracker;

namespace
{

const std::string platformPath =
    "/xyz/openbmc_project/inventory/system/platform/Nvidia_HGX_R_HMC";
const std::string platformName = "Nvidia HGX-R HMC";

const std::unordered_set<std::string> probeInterfaces = {
    "xyz.openbmc_project.FruDevice",
    "xyz.openbmc_project.Configuration.NvBoard",
    "xyz.openbmc_project.Configuration.NvDevice",
};

// What a publish of the platform topology creates: its own interfaces and the
// NvBoard entries that boards probe.
const std::vector<std::string> platformPublish = {
    "xyz.openbmc_project.Inventory.Item",
    "xyz.openbmc_project.Configuration.Platform",
    "xyz.openbmc_project.Configuration.NvBoard",
};

// Boards publish NvDevice records that entities probe.
const std::vector<std::string> boardPublish = {
    "xyz.openbmc_project.Inventory.Item",
    "xyz.openbmc_project.Configuration.NvDevice",
};

// Entities publish daemon configuration nobody probes.
const std::vector<std::string> entityPublish = {
    "xyz.openbmc_project.Inventory.Item",
    "xyz.openbmc_project.Configuration.NSM_Telemetry",
};

} // namespace

TEST(TopologyReadiness, UnlocksMoreRecords)
{
    EXPECT_TRUE(topology_readiness::unlocksMoreRecords(platformPublish,
                                                       probeInterfaces));
    EXPECT_TRUE(
        topology_readiness::unlocksMoreRecords(boardPublish, probeInterfaces));
    EXPECT_FALSE(
        topology_readiness::unlocksMoreRecords(entityPublish, probeInterfaces));
    EXPECT_FALSE(topology_readiness::unlocksMoreRecords({}, probeInterfaces));
}

TEST(TopologyReadiness, NoPlatformNothingReady)
{
    Tracker tracker;
    EXPECT_FALSE(tracker.waiting());
    EXPECT_TRUE(
        tracker.published(entityPublish, probeInterfaces, false).empty());
}

TEST(TopologyReadiness, ReadyAfterTheLastStepOfTheChain)
{
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);

    // Platform topology, policy (FOUND) and dedicated topology files.
    EXPECT_TRUE(
        tracker.published(platformPublish, probeInterfaces, false).empty());
    // Boards.
    EXPECT_TRUE(
        tracker.published(boardPublish, probeInterfaces, false).empty());
    // Entities: nothing probed is created, no scan pending.
    auto ready = tracker.published(entityPublish, probeInterfaces, false);
    ASSERT_EQ(ready.size(), 1U);
    EXPECT_EQ(ready[0].first, platformPath);
    EXPECT_EQ(ready[0].second, platformName);
    EXPECT_FALSE(tracker.waiting());

    // The marker is added once.
    EXPECT_TRUE(tracker.published({}, probeInterfaces, false).empty());
}

TEST(TopologyReadiness, WaitsWhileAScanIsRunningOrQueued)
{
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);

    EXPECT_TRUE(
        tracker.published(entityPublish, probeInterfaces, true).empty());
    EXPECT_TRUE(tracker.waiting());

    // The queued scan publishes nothing new.
    EXPECT_EQ(tracker.published({}, probeInterfaces, false).size(), 1U);
}

TEST(TopologyReadiness, RemovedPlatformStopsWaiting)
{
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);
    tracker.recordRemoved("Some Board");
    EXPECT_TRUE(tracker.waiting());
    tracker.recordRemoved(platformName);
    EXPECT_FALSE(tracker.waiting());
    EXPECT_TRUE(tracker.published({}, probeInterfaces, false).empty());
}

TEST(TopologyReadiness, PlatformPostedAgainWaitsAgain)
{
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);
    EXPECT_EQ(tracker.published({}, probeInterfaces, false).size(), 1U);

    // Removed and found again (FRU gone and back): a new marker follows the
    // new chain.
    tracker.recordRemoved(platformName);
    tracker.platformPosted(platformPath, platformName);
    EXPECT_TRUE(
        tracker.published(platformPublish, probeInterfaces, false).empty());
    EXPECT_EQ(tracker.published(entityPublish, probeInterfaces, false).size(),
              1U);
}

TEST(TopologyReadiness, PlatformPostedAgainKeepsItsMarker)
{
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);
    EXPECT_EQ(tracker.published({}, probeInterfaces, false).size(), 1U);

    // Posted again without being removed: its marker is still on D-Bus, so
    // no second one is added.
    tracker.platformPosted(platformPath, platformName);
    EXPECT_FALSE(tracker.waiting());
    EXPECT_TRUE(tracker.published({}, probeInterfaces, false).empty());
}

TEST(TopologyReadiness, NameChangeOfUnrelatedServiceDoesNotHoldMarker)
{
    ScanTriggers triggers;
    triggers.providerSeen("xyz.openbmc_project.FruDevice");

    EXPECT_FALSE(
        triggers.nameChangeCanAddRecords("xyz.openbmc_project.Time.Manager"));
    EXPECT_TRUE(
        triggers.nameChangeCanAddRecords("xyz.openbmc_project.FruDevice"));

    // The last scan covered every trigger. A rescan queued by an unrelated
    // name change adds no trigger, so the marker is not held back.
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);
    const size_t covered = triggers.covered();
    EXPECT_FALSE(triggers.pendingAfter(covered));
    EXPECT_EQ(tracker
                  .published(entityPublish, probeInterfaces,
                             triggers.pendingAfter(covered))
                  .size(),
              1U);
}

TEST(TopologyReadiness, NameChangeOfProbeProviderHoldsMarker)
{
    ScanTriggers triggers;
    triggers.providerSeen("xyz.openbmc_project.FruDevice");

    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);
    const size_t covered = triggers.covered();

    // fru-device restarts while the publish is under way.
    if (triggers.nameChangeCanAddRecords("xyz.openbmc_project.FruDevice"))
    {
        triggers.probeTrigger();
    }
    EXPECT_TRUE(triggers.pendingAfter(covered));
    EXPECT_TRUE(tracker
                    .published(entityPublish, probeInterfaces,
                               triggers.pendingAfter(covered))
                    .empty());

    // The rescan that covers it publishes nothing new: the marker follows.
    const size_t rescanCovered = triggers.covered();
    EXPECT_EQ(tracker
                  .published({}, probeInterfaces,
                             triggers.pendingAfter(rescanCovered))
                  .size(),
              1U);
}

TEST(TopologyReadiness, ProbeTriggerDuringScanHoldsMarker)
{
    ScanTriggers triggers;
    Tracker tracker;
    tracker.platformPosted(platformPath, platformName);

    const size_t covered = triggers.covered();
    // A probed interface appears after the scan started.
    triggers.probeTrigger();
    EXPECT_TRUE(tracker
                    .published(entityPublish, probeInterfaces,
                               triggers.pendingAfter(covered))
                    .empty());
    EXPECT_TRUE(tracker.waiting());
}
