// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: Copyright (c) 2026 NVIDIA CORPORATION & AFFILIATES

#include "topology_readiness.hpp"

#include <algorithm>

namespace topology_readiness
{

bool unlocksMoreRecords(const std::vector<std::string>& createdInterfaces,
                        const std::unordered_set<std::string>& probeInterfaces)
{
    return std::ranges::any_of(createdInterfaces,
                               [&probeInterfaces](const std::string& iface) {
                                   return probeInterfaces.contains(iface);
                               });
}

void Tracker::platformPosted(const std::string& path,
                             const std::string& configName)
{
    // Its marker is already on D-Bus: posting it again must not add another.
    if (marked.contains(path))
    {
        return;
    }
    pending.insert_or_assign(path, configName);
}

void Tracker::recordRemoved(const std::string& configName)
{
    auto sameConfig = [&configName](const auto& entry) {
        return entry.second == configName;
    };
    std::erase_if(pending, sameConfig);
    std::erase_if(marked, sameConfig);
}

std::vector<std::pair<std::string, std::string>> Tracker::published(
    const std::vector<std::string>& createdInterfaces,
    const std::unordered_set<std::string>& probeInterfaces,
    bool scanRunningOrQueued)
{
    std::vector<std::pair<std::string, std::string>> ready;
    if (pending.empty() || scanRunningOrQueued ||
        unlocksMoreRecords(createdInterfaces, probeInterfaces))
    {
        return ready;
    }
    ready.assign(pending.begin(), pending.end());
    marked.merge(pending);
    pending.clear();
    return ready;
}

} // namespace topology_readiness
