// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright (c) 2026 NVIDIA CORPORATION & AFFILIATES

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

// Topology readiness of a platform.
//
// A platform topology record (Type "Platform", probe TRUE or one FRU; the
// type is reserved for it) unlocks other records over
// several scans: the policy (Type "PlatformPolicy") and other topology
// records probe FOUND on it,
// boards probe its NvBoard entries, entities probe the boards' NvDevice
// records. Each step is published, entity-manager's own InterfacesAdded
// starts the next scan, and so on.
//
// Once a publish creates no interface that any probe listens to, and no scan
// that can add records is running or queued, nothing more can follow from the
// records already published. A rescan started only because an unrelated
// service took or dropped a bus name cannot add records, so it does not hold
// the marker back (see ScanTriggers). entity-manager then adds the
// TopologyReadiness interface to the platform object, after every other object
// of that publish, so a client that receives it has already received every
// record of the platform.
namespace topology_readiness
{

inline constexpr const char* interface =
    "xyz.openbmc_project.Configuration.TopologyReadiness";

// True when one of the created interfaces is named in a probe, so publishing
// it starts another scan.
bool unlocksMoreRecords(const std::vector<std::string>& createdInterfaces,
                        const std::unordered_set<std::string>& probeInterfaces);

// Counts the rescan triggers that can add records: a probed interface added
// or removed, a property of a probed object changed, a ReScan call, or a bus
// name change of a service that hosts a probed interface. Other bus name
// changes still start a rescan (a static provider may have created its
// objects before claiming its name), but they are not counted.
class ScanTriggers
{
  public:
    // A trigger that can add records arrived.
    void probeTrigger()
    {
        ++count;
    }

    // Taken when a scan starts: the triggers that scan covers.
    size_t covered() const
    {
        return count;
    }

    // True when a trigger arrived after the scan that covered `scanCovered`
    // started, so a scan that can add records is running or queued.
    bool pendingAfter(size_t scanCovered) const
    {
        return count != scanCovered;
    }

    // A service that hosts a probed interface, as the mapper reported it.
    void providerSeen(const std::string& busName)
    {
        providers.insert(busName);
    }

    // True when a bus name change of `busName` can add or remove records.
    bool nameChangeCanAddRecords(const std::string& busName) const
    {
        return providers.contains(busName);
    }

  private:
    size_t count = 0;
    std::unordered_set<std::string> providers;
};

class Tracker
{
  public:
    // A platform record was published at path; configName owns its
    // interfaces. Ignored while that platform already has its marker.
    void platformPosted(const std::string& path, const std::string& configName);

    // A record was removed. A platform that had not got its marker yet stops
    // waiting; one that had it can get it again when it is posted again.
    void recordRemoved(const std::string& configName);

    // Called at the end of every publish. Returns the platforms (path, config
    // name) whose marker is added now, and stops tracking them.
    // probeScanPending: a scan that can add records is running or queued.
    std::vector<std::pair<std::string, std::string>> published(
        const std::vector<std::string>& createdInterfaces,
        const std::unordered_set<std::string>& probeInterfaces,
        bool probeScanPending);

    bool waiting() const
    {
        return !pending.empty();
    }

  private:
    // path -> config name, platforms waiting for their marker
    std::map<std::string, std::string> pending;
    // path -> config name, platforms whose marker is on D-Bus
    std::map<std::string, std::string> marked;
};

} // namespace topology_readiness
