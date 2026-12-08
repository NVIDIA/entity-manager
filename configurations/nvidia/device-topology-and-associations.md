# Handling device topology and associations in EM

This note says where a platform writes the relations between its devices, which
relations need a dedicated topology file, and how a backend daemon reads those
files and creates the D-Bus associations. Sections 8 and 9 cover the two
dedicated topologies in use today, the NVLink fabric and the PCIe links, and
describe how nsmd is expected to handle them; those sections are the
requirement for nsmd.

HGX-R is the first platform with dedicated topology files:

- `platform/vrnvl-hgxr-hmc-nvlink-fabric-topology.json`
- `platform/vrnvl-hgxr-hmc-pcie-topology.json`

Readers: platform teams writing EM files, and backend owners (nsmd first)
implementing the readers.

## 1. The model in short

| Layer | File | Probe | Says |
| --- | --- | --- | --- |
| Main topology | `platform/<platform>-platform-topology.json`, one record of `Type: Platform` | `TRUE` or one FRU | the platform, its boards (`NvBoard` entries) and platform-wide values |
| Board | `boards/<board>.json` | the `NvBoard` entry of its slot | the devices of the board (`NvDevice` records) and relations inside the board |
| Entity | `<kind>.json` | the `NvDevice` `Kind` | what a device kind needs from each daemon (`NSM_Telemetry`, `PLDM_*`, ...) |
| Policy | `platform/<platform>-platform-policy.json` | `FOUND(<main topology>)` | per-platform behaviour (enable, disable, tune); never wiring |
| Dedicated topology | `platform/<platform>-<kind>-topology.json` | `FOUND(<main topology>)` | links between devices that do not belong to one board (sections 5, 8, 9) |

The main topology unlocks the policy and the dedicated topology files; boards
unlock entities. EM publishes every record; backend daemons create the device
inventory (device, port and sensor objects) and its associations. The logical
objects that Redfish shows for a fabric (fabric, zone, endpoint) are EM records,
and each carries its own associations (section 6.2).

## 2. Terms

| Term | Meaning |
| --- | --- |
| Association | the triple `[forward, backward, target]` on an `xyz.openbmc_project.Association.Definitions` interface. The object mapper creates `<owner>/<forward>` and `<target>/<backward>`. |
| Owner | the service and object path that host the `Association.Definitions` interface |
| Containment | a relation from an object to the object that contains it (device to chassis, sensor to chassis) |
| Link | a relation between two peers: port to port, port to device, device to device |
| Dedicated topology file (link file) | an EM file that holds links only, by device name |
| Keyword | a property in an EM file that a backend turns into objects or associations (`Switches`, `FabricManager`, `PeerDevice`) |

## 3. Where a relation is written

Answer the questions in order; the first yes decides.

1. **Is it behaviour (enable, disable, tune)?** It is policy, not a relation. A
   relation is never written in a policy file.
2. **Does it point up to the object that contains it?** Write it in the board
   file of the object, or in the main topology for the board entries
   (containment). Example: `ParentChassis`, `LeakDetectorChassis`.
3. **Are both ends inside the same board or the same device?** Write it in the
   board file, or in the entity file for parts of one device. Example: an SXM
   SMA bridges the GPU of its slot.
4. **Anything else** (ends on different boards, a fabric-wide or per-port link
   table): write it in a dedicated topology file (section 5).

Rules for every EM file:

- A device is referred to by its EM `NvDevice` `Name`. EM names are unique on
  the platform, whatever board the device is on.
- No EM file writes the object path of an object that another daemon creates
  (device, port, sensor). Containment targets that EM knows (`chassis/<name>`)
  are allowed in board and topology files, as today. Exception: the
  associations of an EM logical object (next rule).
- A dedicated topology file holds names and keywords only in its exposes: no
  path and no association. The backend that reads the exposes creates every
  association of the objects it owns. Exception: a record that publishes a
  logical object (`Item.Fabric`, `Item.Zone`, `Item.Endpoint`) carries the
  associations of that object as `xyz.openbmc_project.Association.Definitions`
  triples with absolute paths. Their targets may be objects of other daemons
  (switches, processors, managers, sensors); the object mapper keeps a target
  that does not exist yet as pending.
- A shared board file must stay valid on every platform that uses the board, so
  it never names a device of another board.

## 4. Use case catalogue

| # | Relation | Example | Where | Association created by |
| --- | --- | --- | --- | --- |
| **Containment (rule 2)** | | | | |
| 1 | Device to its chassis or slot | `ParentChassis`, `parent_chassis` | board / main topology | EM (board records), the backend (devices) |
| 2 | Top chassis to its FRUs and sub-chassis | `associated_fru`, `all_chassis` | board | EM |
| 3 | Chassis to its manager card | `all_managers` | board | EM |
| 4 | Leak detector or fan zone to a chassis | `LeakDetectorChassis`, `ZoneChassis` | board / main topology | leak detection, fan control |
| 5 | Power and cabling between chassis | `powering`, `downstream_chassis` | board (upstream EM `Port`) | EM |
| **Inside one board or device (rule 3)** | | | | |
| 6 | Parts of one device | CPU memory `parent_processor`, CX transceivers `DownstreamDevices`, IRoT to its SMA `ConnectsToName` | entity / board | EM, the backend |
| 7 | Management bridge to the devices it bridges | `BridgedProcessors` (SXM SMA to GPU), `BridgedEndpoints` (CX SMA to CX, NVMe) | board | the backend |
| 8 | `gpu_sxm` to its GPU and bridge | `ConnectedGPU`, `ConnectedBridge` | board | nsmd |
| 9 | Write-protect group to firmware of the same board | baseboard group to GPU, NVSwitch, HMC firmware | board | nvidia-code-mgmt |
| **Between devices of different boards, or fabric-wide (rule 4)** | | | | |
| 10 | GPU NVLink port to NVSwitch NVLink port | 288 links on HGX-R | NVLink fabric file | nsmd |
| 11 | NVSwitch to NVSwitch | interswitch ports | NVLink fabric file (same board, kept with the fabric) | nsmd |
| 12 | NVSwitch management port to NVLink management NIC | 2 links on HGX-R | NVLink fabric file (same board, kept with the fabric) | nsmd |
| 13 | NVLink fabric to switches, switch chassis, fabric manager; zone and endpoints | `HGX_NVLinkFabric_0` | NVLink fabric file, logical object records | EM (association triples on the fabric and endpoint records) |
| 14 | GPU PCIe port to ConnectX downstream port | GPU `PCIe_0` to CX `DOWN_0` | PCIe topology file | nsmd |
| 15 | ConnectX to an external ConnectX switch | `HGX_PCIeTopology_8/9` | PCIe topology file | EM (fabric, zone, endpoint records), nsmd (switch) |
| **Derived, no configuration** | | | | |
| 16 | GPU processor to all its switches | `all_switches` | from #10 | nsmd |
| 17 | The second direction of each link | switch port `associated_endpoint`, CX `DOWN_0` `associated_endpoint` | from #10 to #15 | nsmd, each device on its own objects |

Relations written today against these rules, to fix:

| Case | Today | Should be |
| --- | --- | --- |
| Chassis parent written as policy | HGX-R policy `ChassisParentAssociation`, `PlugParent` | containment in the board or main topology (#1) |
| Write-protect group naming firmware of another board | baseboard `ConnectX_ProtectedComponents` lists `HGX_FW_ConnectX_*` of the OSFP board | the OSFP board file if the write-protect line is on that board, or a dedicated file |
| FRU association by absolute path | `associated_fru` with `/xyz/openbmc_project/FruDevice/...` | allowed (EM-known object), names preferred |

## 5. When a link needs a dedicated file

A link goes into a dedicated topology file when any of these holds:

- its two ends are on different boards (GPU on the baseboard, ConnectX on the
  OSFP board);
- it is part of a per-port or fabric-wide table (NVLink): even links inside one
  board are kept there, so the fabric is in one place;
- writing it in a board file would make the shared board file name a device of
  another board, or depend on which boards a platform combines;
- it creates logical objects of its own (a fabric, a zone, endpoints).

A link does not need a dedicated file when it is containment, or when both ends
are inside one board and it is not part of a fabric table.

Rules for a dedicated file:

- one file per link family and platform:
  `platform/<platform>-<family>-topology.json`;
- probe `FOUND(<main topology>)`, so the file is published with the platform
  and before topology readiness;
- every link is written once, on one of its two ends (the owning end); both
  devices read the same entry;
- the only contract with the device topology is the device `Name`; a renamed
  device is renamed in both;
- an expose type per kind of content, with a schema in `schemas/`, registered
  in `schemas/exposes_record.json`;
- a record publishes an inventory interface (`Item.Fabric`, `Item.Zone`,
  `Item.Endpoint`) only for a logical object that Redfish shows; otherwise it
  only carries exposes.

## 6. How a backend handles topology and associations

These are requirements for every backend that reads device records and
dedicated topology files.

### 6.1 Reading

1. Subscribe to `InterfacesAdded` and `InterfacesRemoved` from
   `xyz.openbmc_project.EntityManager` on its object manager
   `/xyz/openbmc_project/inventory`. Cache the
   `xyz.openbmc_project.Configuration.*` objects the backend consumes (device
   records, policy, dedicated topology exposes) with the properties carried in
   the signal. Do not create anything yet and do not call `GetAll`.
2. When EM adds `xyz.openbmc_project.Configuration.TopologyReadiness` to the
   main topology object, every record that follows from the platform has been
   published and received. Create the devices and their associations from the
   cache.
3. At start-up, add the match first, then call `GetManagedObjects` once. If the
   readiness interface is already present, fill the cache from the result and
   go to step 2.
4. A record that arrives after readiness (a board whose FRU is read late) is
   created at once, with the policy and links already cached.

### 6.2 Creating associations

1. **A backend sets associations on its own objects.** For a link, each of the
   two devices takes the entry from the cache and sets its own end. No device
   reads or writes another device's objects; no D-Bus call is needed.
2. **Names to paths in the backend.** The backend builds every path from the
   names in the entry and its own path rules. A path change is a backend change
   only.
3. **Reverse names come from the object mapper.** One triple gives both
   directions.
4. **A missing peer is not an error.** The object mapper keeps an association
   to an object that does not exist as pending and creates it when the object
   appears (`addPendingAssociation`, `checkIfPendingAssociation` in
   phosphor-objmgr). The backend sets the association when it creates its own
   object, whatever the order of the devices. If the peer goes away, the mapper
   moves the association back to pending.
5. **Associations of EM logical objects.** EM publishes logical objects (fabric,
   zone, endpoints) with their inventory interface and their own associations,
   written in the record as `xyz.openbmc_project.Association.Definitions`
   triples. One service, EM, hosts every interface on those paths; a backend
   never adds an interface on an EM path. A link that starts on a backend object
   and ends on an EM object (switch port to endpoint) is set by the backend on
   its own object; the reverse lands on the EM object through the object
   mapper.
6. **Keep the names bmcweb reads.** Forward and backward names are the ones
   listed in sections 8 and 9; bmcweb builds the Redfish `Links` from them.

### 6.3 Checks

A CI check on EM files can verify, without knowing the backend:

- every device name in a dedicated file is an `NvDevice` of a platform that
  installs the file;
- every port is within its device's port count and is used once;
- no dedicated file holds an association form or an object path outside the
  `Association.Definitions` of a logical object record.

## 7. Adding a new kind of link

1. Decide the family: an existing dedicated file if the link belongs to it,
   otherwise a new `<platform>-<family>-topology.json`.
2. Define the expose type: device names, port names or numbers, keywords for
   the logical objects. Write the schema and register it.
3. Write the backend requirement in a section like 8 or 9 of this note: what it
   caches, which objects it creates, the path rules, and the associations with
   their forward and backward names.
4. Extend the CI check for the new names and ports.

## 8. NVLink fabric

### 8.1 File

`platform/<platform>-nvlink-fabric-topology.json`, three records, all
`Type: fabrics`:

| Record | Probe | Object | Content |
| --- | --- | --- | --- |
| `HGX_NVLinkFabric_0` | `FOUND('Nvidia HGX-R HMC')` | `fabrics/HGX_NVLinkFabric_0` | `Item.Fabric` (NVLink), the fabric associations (8.4) and the exposes below |
| `HGX_NVLinkFabric_0/zones/0` | `FOUND('Nvidia HGX-R HMC')` | `fabrics/HGX_NVLinkFabric_0/zones/0` | `Item.Zone`: default zone, routing enabled |
| `HGX_NVLinkFabric_0/Endpoints/GPU_$Instance` | each GPU `NvDevice` | `fabrics/HGX_NVLinkFabric_0/Endpoints/GPU_<n>` | `Item.Endpoint` and the endpoint associations (8.4) |

The endpoint record stays in EM for now; it moves to nsmd once nsmd creates
fabric endpoints (section 12).

The zone and endpoint records use `Custom_Name`, so EM keeps the slashes of
`Name` as path segments. `Custom_Name` is an NVIDIA EM change (`9ac141c2`), not
upstream. An endpoint exists only for a GPU that the device topology declares.

| Expose | One per | Holds |
| --- | --- | --- |
| `NVLinkFabric` | fabric | `Name`, member `Switches` (device names), `FabricManager` (fabric manager object name), `Zone` (default zone name) |
| `NVLinkPorts` | switch whose ports are not all NVLink ports to endpoints | physical ports used as `InterswitchPort` and as `NVLinkManagement`; every other port has the kind's default role (`NVLink`) |
| `NVLinkLinks` | device that owns links | its links, grouped by peer device: `Port[i]` of `Device` is linked to `PeerPort[i]` of `PeerDevice`, physical port numbers |

The owner of a link is the GPU for GPU to switch links, the management NIC for
NIC to switch links, and the lower switch instance for switch to switch links.

HGX-R: 293 links (8 GPUs with 36 links each, 9 to each switch; 2 management
links; 3 interswitch links).

| Switch | `InterswitchPort` | `NVLinkManagement` |
| --- | --- | --- |
| `HGX_NVSwitch_0` | 72, 73 | none |
| `HGX_NVSwitch_1` | 72, 73 | none |
| `HGX_NVSwitch_2` | 72 | 73 |
| `HGX_NVSwitch_3` | 73 | 72 |

### 8.2 Naming

| Item | Rule | HGX-R example |
| --- | --- | --- |
| Device base name | device name without the platform prefix (`$Platform.NamePrefix`) | `NVSwitch_2`, `GPU_0` |
| Port name | `<Role>_<k>`, `k` = position of the physical port among the device's ports of that role, in port order | switch 3 port 72 is `NVLinkManagement_0`, port 73 is `InterswitchPort_0` |
| NSM logical port number | physical port + 1 | switch 3 port 72 is logical port 73 |
| Fabric object | `fabrics/<fabric Name>` | `fabrics/HGX_NVLinkFabric_0` |
| Switch object | `fabrics/<fabric>/Switches/<switch base>` | `fabrics/HGX_NVLinkFabric_0/Switches/NVSwitch_2` |
| Endpoint object | `fabrics/<fabric>/Endpoints/<GPU base>` | `fabrics/HGX_NVLinkFabric_0/Endpoints/GPU_0` |
| Zone object | `fabrics/<fabric>/zones/<Zone>` | `fabrics/HGX_NVLinkFabric_0/zones/0` |

GPU ports are `NVLink_<physical port>` and NIC ports `NVLinkManagement_<physical
port>`, since all their ports have one role. Switch ports 0 to 71 are
`NVLink_<physical port>` on HGX-R.

### 8.3 How nsmd handles it

1. **Cache.** Keep `Configuration.NVLinkFabric`, `NVLinkPorts` and
   `NVLinkLinks` from `InterfacesAdded`, with the device records (section 6.1).
2. **At topology readiness, switches.** For each device in `Switches`, create
   its switch object under the fabric, linked to its chassis and to the fabric
   manager.
3. **Ports.** For each GPU, switch and NIC, create its port objects. A switch
   port's role comes from `NVLinkPorts` (default `NVLink`); its name and logical
   number from section 8.2.
4. **Links.** For each device, take every `NVLinkLinks` entry where it is
   `Device` or `PeerDevice`, and set the associations of its own end (8.4) with
   the peer paths from the path rules below.
5. **Derived.** Set the GPU processor `all_switches` to the distinct peer
   switches of its links.
6. **Fabric objects.** None: the fabric, zone and endpoint records carry their
   own associations. nsmd creates its switch objects at the paths those
   associations name, and does not set `fabrics` on a switch (the fabric's
   `all_switches` gives it).
7. **Later changes.** A device created after readiness gets its links at
   creation; associations to peers not yet created stay pending in the mapper.

Path rules for the peer:

| Link, seen from | Peer device path | Peer port path |
| --- | --- | --- |
| GPU NVLink | `fabrics/<fabric>/Switches/{peerBase}` | `.../Switches/{peerBase}/Ports/{peerPort}` |
| NVSwitch NVLink (to a GPU) | `fabrics/<fabric>/Endpoints/{peerBase}` | `accelerator/{peerBase}/Ports/{peerPort}` |
| NVSwitch interswitch | `fabrics/<fabric>/Switches/{peerBase}` | `.../Switches/{peerBase}/Ports/{peerPort}` |
| NVSwitch management port | `chassis/{peerDevice}/NetworkAdapters/{peerBase}` | NIC port object |
| NIC management port | `fabrics/<fabric>/Switches/{peerBase}` | `.../Switches/{peerBase}/Ports/{peerPort}` |

`{peerBase}` is the peer name without the platform prefix, `{peerPort}` the
peer port name. The `fabrics/`, `chassis/` and `accelerator/` prefixes are
relative to nsmd's inventory root; the exact prefixes are nsmd's to confirm.

### 8.4 Associations

Set by nsmd, each device on its own objects, from `NVLinkLinks`:

| Object | Forward | Backward | Target |
| --- | --- | --- | --- |
| GPU NVLink port | `associated_switch` | `connected_port` | peer switch |
| GPU NVLink port | `switch_port` | `processor_port` | peer switch port |
| GPU processor | `all_switches` | `processor` | each distinct peer switch |
| NVSwitch NVLink port (to a GPU) | `associated_endpoint` | `connected_port` | GPU endpoint |
| NVSwitch interswitch port | `associated_switch` | `connected_port` | peer switch |
| NVSwitch interswitch port | `switch_port` | `switch_port` | peer switch port |
| NVSwitch management port | `associated_pcie_bridge` | `connected_port` | NIC network adapter |
| NIC management port | `associated_switch` | `connected_port` | peer switch |
| NIC management port | `switch_port` | `pcie_bridge_port` | peer switch port |

Set by EM, written in the fabric and endpoint records as
`xyz.openbmc_project.Association.Definitions` triples (absolute paths; the
`fabrics/`, `chassis/`, `managers/` and `accelerator/` prefixes below are under
`/xyz/openbmc_project/inventory/system`):

| Object | Forward | Backward | Target |
| --- | --- | --- | --- |
| Fabric | `all_switches` | `fabrics` | `fabrics/<fabric>/Switches/{switch base}`, each switch of `Switches` |
| Fabric | `parent_chassis` | `fabrics` | `chassis/{switch device name}`, each switch of `Switches` |
| Fabric | `fabric_manager` | `fabric` | `managers/<FabricManager>` |
| Fabric | `switch_config_updater` | `fabrics` | `/com/nvidia/NVSwitchConfig` (nsmd constant for NVSwitch fabrics) |
| Endpoint | `entity_link` | `endpoint` | the GPU processor `accelerator/{GPU base}` |
| Endpoint | `zone` | `zone_endpoints` | `fabrics/<fabric>/zones/<Zone>` |
| Endpoint | `switch` | `all_endpoints` | `fabrics/<fabric>/Switches/{switch base}`, each switch of `Switches` |

The zone record has no associations of its own: its `zone_endpoints` is the
reverse of the endpoint `zone`. The endpoint `connected_port` is the reverse of
the switch port `associated_endpoint`.

The EM rows are the associations seen on an HGX-R HMC running the legacy image
(HR-2610-05.0), where the fabric, zone and endpoint are EM objects too. Only the
endpoint `entity_link` target changes, from `processors/GPU_<n>` to nsmd's
`accelerator/GPU_<n>`.

### 8.5 Redfish result

| Redfish | Comes from |
| --- | --- |
| `Fabrics/HGX_NVLinkFabric_0` and its `Switches`, `Endpoints`, `Zones` collections | EM fabric, zone and endpoint objects and the fabric associations; nsmd switch objects |
| Switch port `Links.ConnectedPorts`, `Links.AssociatedEndpoints`, `Links.ConnectedSwitches` | nsmd link associations |
| GPU port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | nsmd link associations |
| NIC port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | nsmd link associations |
| Endpoint `ConnectedEntities`, `Links.Zones` | EM endpoint `entity_link` and `zone` |
| Endpoint `Links.ConnectedPorts` | nsmd switch port `associated_endpoint` (reverse `connected_port`) and GPU `all_switches` |
| Zone `Links.Endpoints`, switch `Links.Endpoints` | EM endpoint `zone` and `switch` |

## 9. PCIe topology

### 9.1 File

`platform/<platform>-pcie-topology.json`, one record `HGX_PCIeLinks_0`,
`Type: fabrics`, probe `FOUND('Nvidia HGX-R HMC')`. The record has no
`Item.Fabric`, so it is not a Redfish fabric; it only carries the exposes,
published as `Configuration.PCIeLinks` and `Configuration.PCIeSwitchFunctions`.

| Expose | One per | Holds |
| --- | --- | --- |
| `PCIeLinks` | device that owns PCIe links to another board | `Port` of `Device` is linked to `PeerPort` of `PeerDevice`; port object names |
| `PCIeSwitchFunctions` | device with switch functions that nsmd creates | the `Device` they query, and a `Functions` array: per function the `Fabric` and `Switch` names, the `UpstreamPortIndex` it owns, port name prefixes |

One `Functions` entry replaces the legacy pair `NSM_MultiPortPCIeSwitchDevice`
and `NSM_PCIeRetimer_MultiPCIeLink`: from it nsmd creates the switch
`fabrics/<Fabric>/Switches/<Switch>` and its ports with their sensors, and sets
the switch `parent_chassis` (`chassis/<Device>`) and `fabrics`
(`fabrics/<Fabric>`) and the ports' `parent_device`. A device in several
fabrics has one entry per fabric; no two entries of a device own the same
upstream port. EM publishes each entry as its own interface
(`PCIeSwitchFunctions.Functions<N>`) before the record's base interface, as for
`NSM_Policy.Policy<N>`.

nsmd reads the record at a fixed path derived from the device name,
`fabrics/<prefix>PCIeLinks_0/<Device>_PCIeSwitchFunctions`; a device without
the record has no switch functions.

What nsmd creates for a function is turned on and off in the record only, never
through `NSM_Policy` or `FeatureOverrides`. Every toggle is optional and `true`
when absent, so a record without toggles creates everything:

| Key | Level | Turns off when `false` |
| --- | --- | --- |
| `Enabled` | record | every function of the device |
| `Enabled` | `Functions` entry | this function |
| `SwitchEnabled` | `Functions` entry | the switch object; needs `PortsEnabled: false`, since the ports' `parent_device` is the switch |
| `PortsEnabled` | `Functions` entry | the ports under the switch |
| `PortConfigurationInfoEnabled` | `Functions` entry | the configuration information (`PCIeEqualization`) on the upstream port |
| `PortLanesEnabled` | `Functions` entry | the `Lanes/<n>` objects under the ports |
| `PortTelemetryGroups` | `Functions` entry | the PCIe telemetry groups not listed; items from 1, 2, 3, 4, 5, 7, 10, default all, at least one (EM does not publish an empty array; to poll none, set `PortsEnabled: false`) |

nsmd rejects a record where two enabled functions own the same upstream port.
Example, a device with one function trimmed and one turned off:

```json
{
    "Device": "HGX_ConnectX_7",
    "Functions": [
        {
            "Fabric": "HGX_PCIeTopology_9",
            "PortConfigurationInfoEnabled": false,
            "PortLanesEnabled": false,
            "PortTelemetryGroups": [1, 3, 7],
            "Switch": "ConnectX_Switch_7",
            "UpstreamPortIndex": 1
        },
        {
            "Enabled": false,
            "Fabric": "HGX_PCIeTopology_7",
            "Switch": "ConnectX_Switch_7",
            "UpstreamPortIndex": 0
        }
    ],
    "Name": "HGX_ConnectX_7_PCIeSwitchFunctions",
    "Type": "PCIeSwitchFunctions"
}
```

HGX-R has one function on each of two devices, for the external fabrics, with no
toggles set:

| Record | `Device` | `Fabric` | `Switch` | `UpstreamPortIndex` |
| --- | --- | --- | --- | --- |
| `HGX_ConnectX_1_PCIeSwitchFunctions` | `HGX_ConnectX_1` | `HGX_PCIeTopology_8` | `ConnectX_Switch_1` | 1 |
| `HGX_ConnectX_7_PCIeSwitchFunctions` | `HGX_ConnectX_7` | `HGX_PCIeTopology_9` | `ConnectX_Switch_7` | 1 |

HGX-R values, from the develop HGX-R configuration
(`hgxr_static_inventory.json` `CONNECTED_CX9_INSTANCE_NUM` and
`hgxr_bf4_astra_fabric.json`):

| GPU | Port | ConnectX | Port |
| --- | --- | --- | --- |
| `HGX_GPU_0` | `PCIe_0` | `HGX_ConnectX_0` | `DOWN_0` |
| `HGX_GPU_1` | `PCIe_0` | `HGX_ConnectX_1` | `DOWN_0` |
| `HGX_GPU_2` | `PCIe_0` | `HGX_ConnectX_3` | `DOWN_0` |
| `HGX_GPU_3` | `PCIe_0` | `HGX_ConnectX_2` | `DOWN_0` |
| `HGX_GPU_4` | `PCIe_0` | `HGX_ConnectX_4` | `DOWN_0` |
| `HGX_GPU_5` | `PCIe_0` | `HGX_ConnectX_5` | `DOWN_0` |
| `HGX_GPU_6` | `PCIe_0` | `HGX_ConnectX_6` | `DOWN_0` |
| `HGX_GPU_7` | `PCIe_0` | `HGX_ConnectX_7` | `DOWN_0` |

The external fabrics, held by the EM records below. Port names are nsmd's: the
switch's downstream ports are numbered from 0 (`NsmPCIePortDiscovery`), as in
the legacy `hgxr_bf4_astra_fabric.json`:

| External fabric | Switch | `DOWN_0` | `DOWN_1` | `DOWN_2` |
| --- | --- | --- | --- | --- |
| `HGX_PCIeTopology_8` | `HGX_ConnectX_1` | `HGX_ConnectX_0` | `HGX_ConnectX_2` | `HGX_ConnectX_3` |
| `HGX_PCIeTopology_9` | `HGX_ConnectX_7` | `HGX_ConnectX_5` | `HGX_ConnectX_4` | `HGX_ConnectX_6` |

The same file holds the logical objects of the external fabrics as EM records,
each with its own associations (9.3), all `Type: fabrics`:

| Record | Probe | Object | Content |
| --- | --- | --- | --- |
| `HGX_PCIeTopology_8`, `HGX_PCIeTopology_9` | the `NvDevice` of the `Switch` device | external fabric | `Item.Fabric` (PCIe) |
| `HGX_PCIeTopology_8/zones/0`, `HGX_PCIeTopology_9/zones/0` | the `NvDevice` of the `Switch` device | external fabric zone | `Item.Zone`: default zone, routing enabled |
| `HGX_PCIeTopology_<x>/Endpoints/ConnectX_Switch_<p>` | the `NvDevice` of `HGX_ConnectX_<p>` | endpoint of a peer ConnectX in an external fabric | `Item.Endpoint` |

The external fabric is described once, by these records: the switch device is
the fabric `chassis`, each peer ConnectX has an endpoint whose `connected_port`
names the downstream port. The ConnectX fabrics `HGX_PCIeTopology_0` to
`_7`, their zones and the GPU endpoints in them stay with nsmd (9.2).

### 9.2 How nsmd handles it

1. **Cache.** Keep `Configuration.PCIeLinks` with the device records (section
   6.1).
2. **GPU to ConnectX links.** nsmd already creates each ConnectX's own PCIe
   fabric `PCIeTopology_<n>` with its switch `ConnectX_Switch_<n>` and ports
   (`cx_io.hpp`). At topology readiness, the GPU and the ConnectX each take the
   `PCIeLinks` entries where they are an end and set their own associations
   (9.3). The ConnectX creates the GPU's endpoint in its own fabric, named from
   the peer.
3. **Switch functions.** For each `Functions` entry of a device, create the
   switch and its ports (9.1). The records add to the device's own switch from
   its feature map; that switch then keeps to upstream port 0, so the two do
   not share a port. The fabric, zone and endpoints of the external fabrics are
   EM records.
4. **Later changes.** As in 8.3 step 7.

Path rules for the peer:

| Link, seen from | Peer device path | Peer port path |
| --- | --- | --- |
| GPU PCIe | `fabrics/<prefix>PCIeTopology_{peerIndex}/Switches/ConnectX_Switch_{peerIndex}` | `.../Ports/{peerPort}` |
| ConnectX PCIe (to a GPU) | `fabrics/<prefix>PCIeTopology_{index}/Endpoints/{peerBase}` | `accelerator/{peerBase}/Ports/{peerPort}` |

`{peerIndex}` is the trailing number of the peer name, `{index}` that of the
device itself. The external switch downstream ports need no peer path: their
link to the endpoint is the reverse of the EM endpoint `connected_port`.

### 9.3 Associations

Set by nsmd, each device on its own objects:

| Object | Forward | Backward | Target |
| --- | --- | --- | --- |
| GPU `PCIe_0` | `associated_switch` | `connected_port` | the ConnectX switch |
| GPU `PCIe_0` | `switch_port` | `processor_port` | ConnectX `DOWN_0` |
| GPU PCIe device | `connected_port` | `connected_pciedevice` | ConnectX `DOWN_0` |
| ConnectX `DOWN_0` | `associated_endpoint` | `connected_port` | the GPU endpoint in the ConnectX fabric |
| ConnectX fabric endpoint of the GPU | `entity_link` | `endpoint` | the GPU processor `accelerator/{peerBase}` |
| ConnectX switch | `processor` | `all_switches` | the GPU processor |
| External switch | `parent_chassis` | `all_switches` | `chassis/{Switch device}` |
| External switch | `fabrics` | `all_switches` | the external fabric |
| External switch | `all_states` | `parent_device` | each of its ports |

Set by EM, written in the external fabric and endpoint records as
`xyz.openbmc_project.Association.Definitions` triples (absolute paths under
`/xyz/openbmc_project/inventory/system`):

| Object | Forward | Backward | Target |
| --- | --- | --- | --- |
| External fabric | `chassis` | `fabrics` | `chassis/{Switch device}` |
| External fabric | `all_switches` | `fabrics` | its switch `fabrics/<Name>/Switches/ConnectX_Switch_<switch index>` |
| External fabric endpoint | `entity_link` | `endpoint` | the peer ConnectX's own switch `fabrics/HGX_PCIeTopology_<p>/Switches/ConnectX_Switch_<p>` |
| External fabric endpoint | `switch` | `all_endpoints` | the external switch |
| External fabric endpoint | `zone` | `zone_endpoints` | `fabrics/<Name>/zones/0` |
| External fabric endpoint | `connected_port` | `associated_endpoint` | the switch downstream `Port` |

The external zones have no associations of their own. These rows are the
associations of the legacy HGX-R configuration (`hgxr_bf4_astra_fabric.json`),
plus the endpoint `connected_port`, which the legacy image did not have. On the
legacy image nsmd hosted the external fabrics, zones and endpoints, and the
fabric carried `Common.UUID`; the EM fabric has no UUID, which bmcweb's Fabric
resource does not read.

### 9.4 Redfish result

| Redfish | Comes from |
| --- | --- |
| `Fabrics/HGX_PCIeTopology_<n>` switch ports `Links.AssociatedEndpoints` | ConnectX link associations |
| GPU PCIe port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | GPU link associations |
| `Fabrics/HGX_PCIeTopology_8/9`, their `Zones` and `Endpoints`; zone and switch `Links.Endpoints`; endpoint `ConnectedEntities`, `Links.Zones` | EM external fabric, zone and endpoint records |
| External switch and its ports, port `Links.AssociatedEndpoints` | nsmd switch; reverse of the EM endpoint `connected_port` |
| External endpoint `Links.ConnectedPorts` | empty: bmcweb looks for the peer ConnectX switch's `all_switches`, which nothing sets |

## 10. Develop compared with this model

| Relation | Develop | This model |
| --- | --- | --- |
| Containment, same-board relations (#1 to #9) | board, topology and entity files | unchanged |
| NVLink links (#10 to #12) | `hgxr_link_topology.json` generated in `meta-hgxr` from `HGXR_NVLink_Mapping.xlsx`: per-port records with full-path associations, read by nsmd's topology binder | NVLink fabric file, names only |
| NVLink fabric objects (#13) | not in develop EM for HGX-R | EM logical objects with their own associations, plus keywords |
| GPU to ConnectX (#14) | not on develop; in the legacy `hgxr/` configuration as `CONNECTED_CX9_INSTANCE_NUM` | PCIe topology file |
| ConnectX to external switch (#15) | `NSM_Astra` lists `HGX_PCIeTopology_8/9` by name only; wiring in the legacy `hgxr_bf4_astra_fabric.json` | PCIe topology file |
| Derived (#16, #17) | from the generated file; some second directions missing | nsmd, from the link entries |

## 11. Porting checklist

1. Write the main topology, boards and entities. No link to another board in a
   board file; no relation in the policy file.
2. List the platform's relations and place each with section 3.
3. For each link family, write the dedicated file (sections 8, 9): names only,
   each link once, probe `FOUND(<main topology>)`.
4. Check every device name in the dedicated files against the platform's
   topology and every port against its device.
5. Install the dedicated files with the platform's other EM files.

No generator is needed: a link table is the hardware port map written as JSON,
grouped so it can be read against the mapping sheet.

## 12. Status and open points

- nsmd does not yet read the `NVLink*` and `PCIe*` exposes; sections 8.3 and
  9.2 are the requirement for it. Until then HGX-R installs the generated
  `hgxr_link_topology.json` from `meta-hgxr`; the openbmc change that installs
  the dedicated files instead and drops the generator and the mapping sheet
  goes in with the nsmd change.
- Topology readiness (`Configuration.TopologyReadiness`) is a separate EM
  change.
- The associations with an EM-owned end (fabric, endpoints, endpoint
  `entity_link`) stay in the EM fabric records (rule 6.2.5), as in the draft
  that proposed the association rules and as on the legacy HGX-R image. Every
  path of a logical object has one owning service, EM.
- The EM records name objects of other daemons: nsmd switches
  (`fabrics/HGX_NVLinkFabric_0/Switches/NVSwitch_<k>`), the fabric manager
  (`managers/HGX_FabricManager_0`) and the GPU (`accelerator/GPU_<n>`). Until
  those objects exist the associations stay pending; the names are to be checked
  against the image that installs this file.
- The legacy HGX-R image also linked the switch temperature and power sensors to
  the fabric (reverse-only `fabric` associations). The fabric record does not
  carry them.
- The endpoint record stays in EM until nsmd creates fabric endpoints. Removing
  it earlier loses the Endpoints collection, the switch and zone
  `Links.Endpoints`, the switch port `AssociatedEndpoints`, and the switch port
  `ConnectedPorts` to the GPU port (bmcweb reads `processor_port` only through
  `associated_endpoint`).
- The external PCIe fabrics `HGX_PCIeTopology_8/9`, their zones and endpoints
  are EM records (section 9). The ConnectX fabrics `HGX_PCIeTopology_0` to `_7`
  stay with nsmd for now. nsmd names them `{platformPrefix}PCIeTopology_{deviceBase}`
  (`HGX_PCIeTopology_ConnectX_<n>`), so the external endpoint `entity_link`
  target `fabrics/HGX_PCIeTopology_<p>/Switches/ConnectX_Switch_<p>` stays
  pending until nsmd creates the ConnectX switch under that name; the HGX-R
  ConnectX records also carry no `SwitchName` for the switch feature.
- nsmd does not yet read `PCIeSwitchFunctions`. Until it does, the switches
  `ConnectX_Switch_1/7` under `HGX_PCIeTopology_8/9` and their ports are not
  created, and the EM fabric `all_switches` and endpoint `switch` and
  `connected_port` stay pending. On the legacy HGX-R image the switch under
  `HGX_PCIeTopology_8` had no ports; check on the HMC that `HGX_ConnectX_1` and
  `_7` report upstream port 1. `NSM_Astra` in `HGX_Baseboard_HGXR.json` also
  lists `HGX_PCIeTopology_8/9`; it can go once nsmd reads the switch
  functions.
- The switch function toggles (9.1) need nsmd support: the creator reads them
  from the record, and `NsmPCIePortDiscovery` takes them as options in place of
  creating configuration information, lanes and every telemetry group on each
  port. A generic `NSM_Policy` `"Enabled"` on the nsmd feature would still turn
  the feature off unless nsmd marks it as not overridable; the toggles are not
  meant to be set there. The fractal mockup has no `PCIeEqualization` on the
  external switch `UP_0`; if that is intended, set
  `PortConfigurationInfoEnabled: false` on the HGX-R entries. The `External*`
  features in the nsmd `cx_io` map do the same job as the switch functions and
  go when nsmd reads them.
- GPU PCIe port name `PCIe_0` and the nsmd path prefixes (`accelerator/`,
  `fabrics/`) to be confirmed against nsmd.
- The NVLink endpoint record probes every `gpu` `NvDevice` of generation `vr`.
  It is correct only because the file is installed on HGX-R alone; a platform
  with two fabrics, or GPUs outside the fabric, needs a narrower probe.
- The NVSwitch board records still carry `PortName0`/`PortName1` for the PLDM
  port sensors 5572 and 5573, the same port role information as `NVLinkPorts`;
  to move once pldm can read it from the fabric file.
- The three relations listed at the end of section 4 are not changed here.
