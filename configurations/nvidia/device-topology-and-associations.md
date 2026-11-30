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
inventory (device, port and sensor objects) and its associations.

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
  are allowed in board and topology files, as today.
- A dedicated topology file holds names and keywords only: no path and no
  association in any EM form (`Associations`, `Parent_Chassis`,
  `xyz.openbmc_project.Association.Definitions`). The backend that reads it
  creates every association.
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
| 13 | NVLink fabric to switches, switch chassis, fabric manager; zone and endpoints | `HGX_NVLinkFabric_0` | NVLink fabric file, keywords | nsmd |
| 14 | GPU PCIe port to ConnectX downstream port | GPU `PCIe_0` to CX `DOWN_0` | PCIe topology file | nsmd |
| 15 | ConnectX to an external ConnectX switch | `HGX_PCIeTopology_8/9` | PCIe topology file | nsmd |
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
   zone, endpoints) with their inventory interfaces only. The backend that owns
   the topology adds an `Association.Definitions` interface on those paths from
   its own connection; the object mapper keeps associations per owning service
   and path, so the interface joins the EM object.
6. **Keep the names bmcweb reads.** Forward and backward names are the ones
   listed in sections 8 and 9; bmcweb builds the Redfish `Links` from them.

### 6.3 Checks

A CI check on EM files can verify, without knowing the backend:

- every device name in a dedicated file is an `NvDevice` of a platform that
  installs the file;
- every port is within its device's port count and is used once;
- no dedicated file holds an association form or an object path.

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
| `HGX_NVLinkFabric_0` | `FOUND('Nvidia HGX-R HMC')` | `fabrics/HGX_NVLinkFabric_0` | `Item.Fabric` (NVLink) and the exposes below |
| `HGX_NVLinkFabric_0/zones/0` | `FOUND('Nvidia HGX-R HMC')` | `fabrics/HGX_NVLinkFabric_0/zones/0` | `Item.Zone`: default zone, routing enabled |
| `HGX_NVLinkFabric_0/Endpoints/GPU_$Instance` | each GPU `NvDevice` | `fabrics/HGX_NVLinkFabric_0/Endpoints/GPU_<n>` | `Item.Endpoint` |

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
   switches of its links, and the endpoint `entity_link`.
6. **Fabric objects.** Add `Association.Definitions` on the EM fabric and
   endpoint paths from the `NVLinkFabric` keywords (8.4).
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
| Fabric (EM object) | `all_switches` | `fabrics` | each switch object of `Switches` |
| Fabric (EM object) | `parent_chassis` | `fabrics` | `chassis/{switch device name}`, each switch of `Switches` |
| Fabric (EM object) | `fabric_manager` | `fabric` | `managers/<FabricManager>` |
| Fabric (EM object) | `switch_config_updater` | `fabrics` | `/com/nvidia/NVSwitchConfig` (nsmd constant for NVSwitch fabrics) |
| Endpoint (EM object) | `zone` | `zone_endpoints` | `fabrics/<fabric>/zones/<Zone>` |
| Endpoint (EM object) | `switch` | `all_endpoints` | each switch object of `Switches` |
| Endpoint (EM object) | `entity_link` | `endpoint` | the GPU processor `accelerator/{GPU base}` |

### 8.5 Redfish result

| Redfish | Comes from |
| --- | --- |
| `Fabrics/HGX_NVLinkFabric_0` and its `Switches`, `Endpoints`, `Zones` collections | EM fabric, zone and endpoint objects; nsmd switch objects and fabric associations |
| Switch port `Links.ConnectedPorts`, `Links.AssociatedEndpoints`, `Links.ConnectedSwitches` | nsmd link associations |
| GPU port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | nsmd link associations |
| NIC port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | nsmd link associations |
| Endpoint `ConnectedEntities`, `Links.ConnectedPorts`, `Links.Zones` | nsmd `entity_link`, zone and link associations |
| Zone `Links.Endpoints`, switch `Links.Endpoints` | nsmd endpoint associations |

## 9. PCIe topology

### 9.1 File

`platform/<platform>-pcie-topology.json`, one record `HGX_PCIeLinks_0`,
`Type: fabrics`, probe `FOUND('Nvidia HGX-R HMC')`. The record has no
`Item.Fabric`, so it is not a Redfish fabric; it only carries the exposes,
published as `Configuration.PCIeLinks` and `Configuration.PCIeExternalFabric`.

| Expose | One per | Holds |
| --- | --- | --- |
| `PCIeLinks` | device that owns PCIe links to another board | `Port` of `Device` is linked to `PeerPort` of `PeerDevice`; port object names |
| `PCIeExternalFabric` | PCIe fabric formed by the external switch function of a device | fabric `Name`, the `Switch` device, and for each downstream `Port` the `PeerDevice` reached through it |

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

| External fabric | Switch | `DOWN_1` | `DOWN_2` | `DOWN_3` |
| --- | --- | --- | --- | --- |
| `HGX_PCIeTopology_8` | `HGX_ConnectX_1` | `HGX_ConnectX_0` | `HGX_ConnectX_2` | `HGX_ConnectX_3` |
| `HGX_PCIeTopology_9` | `HGX_ConnectX_7` | `HGX_ConnectX_5` | `HGX_ConnectX_4` | `HGX_ConnectX_6` |

### 9.2 How nsmd handles it

1. **Cache.** Keep `Configuration.PCIeLinks` and `PCIeExternalFabric` with the
   device records (section 6.1).
2. **GPU to ConnectX links.** nsmd already creates each ConnectX's own PCIe
   fabric `PCIeTopology_<n>` with its switch `ConnectX_Switch_<n>` and ports
   (`cx_io.hpp`). At topology readiness, the GPU and the ConnectX each take the
   `PCIeLinks` entries where they are an end and set their own associations
   (9.3). The ConnectX creates the GPU's endpoint in its own fabric, named from
   the peer.
3. **External fabrics.** For each `PCIeExternalFabric`, create the fabric
   `fabrics/<Name>` with zone 0, the switch `ConnectX_Switch_<switch index>`
   under it (switch function of the `Switch` device, with an upstream port and
   the listed downstream ports), and one endpoint per `Endpoints` entry, named
   `ConnectX_Switch_<peer index>`. Set the associations of 9.3.
4. **Later changes.** As in 8.3 step 7.

Path rules for the peer:

| Link, seen from | Peer device path | Peer port path |
| --- | --- | --- |
| GPU PCIe | `fabrics/<prefix>PCIeTopology_{peerIndex}/Switches/ConnectX_Switch_{peerIndex}` | `.../Ports/{peerPort}` |
| ConnectX PCIe (to a GPU) | `fabrics/<prefix>PCIeTopology_{index}/Endpoints/{peerBase}` | `accelerator/{peerBase}/Ports/{peerPort}` |
| External switch downstream port | `fabrics/<external fabric>/Endpoints/ConnectX_Switch_{peerIndex}` | none (the peer is an endpoint) |

`{peerIndex}` is the trailing number of the peer name, `{index}` that of the
device itself.

### 9.3 Associations

| Object | Forward | Backward | Target |
| --- | --- | --- | --- |
| GPU `PCIe_0` | `associated_switch` | `connected_port` | the ConnectX switch |
| GPU `PCIe_0` | `switch_port` | `processor_port` | ConnectX `DOWN_0` |
| GPU PCIe device | `connected_port` | `connected_pciedevice` | ConnectX `DOWN_0` |
| ConnectX `DOWN_0` | `associated_endpoint` | `connected_port` | the GPU endpoint in the ConnectX fabric |
| ConnectX fabric endpoint of the GPU | `entity_link` | `endpoint` | the GPU processor `accelerator/{peerBase}` |
| ConnectX switch | `processor` | `all_switches` | the GPU processor |
| External fabric | `chassis` | `fabrics` | `chassis/{Switch device}` |
| External fabric | `all_switches` | `fabrics` | its switch |
| External switch | `parent_chassis` | `all_switches` | `chassis/{Switch device}` |
| External switch | `fabrics` | `all_switches` | the external fabric |
| External switch | `all_states` | `parent_device` | each of its ports |
| External fabric endpoint | `entity_link` | `endpoint` | the peer ConnectX's own switch `fabrics/<prefix>PCIeTopology_{peerIndex}/Switches/ConnectX_Switch_{peerIndex}` |
| External fabric endpoint | `switch` | `all_endpoints` | the external switch |
| External fabric endpoint | `zone` | `zone_endpoints` | `fabrics/<Name>/zones/0` |
| External fabric endpoint | `connected_port` | `associated_endpoint` | the switch downstream `Port` |

The external fabric rows are the associations of the develop HGX-R
configuration (`hgxr_bf4_astra_fabric.json`), now created by nsmd from names.

### 9.4 Redfish result

| Redfish | Comes from |
| --- | --- |
| `Fabrics/HGX_PCIeTopology_<n>` switch ports `Links.AssociatedEndpoints` | ConnectX link associations |
| GPU PCIe port `Links.ConnectedSwitches`, `Links.ConnectedSwitchPorts` | GPU link associations |
| `Fabrics/HGX_PCIeTopology_8/9` with switch, zone and endpoints | nsmd, from `PCIeExternalFabric` |

## 10. Develop compared with this model

| Relation | Develop | This model |
| --- | --- | --- |
| Containment, same-board relations (#1 to #9) | board, topology and entity files | unchanged |
| NVLink links (#10 to #12) | `hgxr_link_topology.json` generated in `meta-hgxr` from `HGXR_NVLink_Mapping.xlsx`: per-port records with full-path associations, read by nsmd's topology binder | NVLink fabric file, names only |
| NVLink fabric objects (#13) | not in develop EM for HGX-R | EM logical objects plus keywords; nsmd associations |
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
- The draft that proposed the association rules kept the associations with an
  EM-owned end (fabric, zone, endpoints, endpoint `entity_link`) in the EM
  fabric records. Here they move to nsmd (rule 6.2.5), so no EM file holds an
  association or an nsmd path. To agree with the draft's author.
- Rule 6.2.5 relies on nsmd hosting `Association.Definitions` on paths where EM
  hosts the inventory interface; to be checked on the HMC that bmcweb shows
  the fabric links unchanged.
- `NSM_Astra` in `HGX_Baseboard_HGXR.json` lists `HGX_PCIeTopology_8/9`, which
  `PCIeExternalFabric` now describes; one of the two goes once nsmd reads the
  PCIe file.
- GPU PCIe port name `PCIe_0` and the nsmd path prefixes (`accelerator/`,
  `fabrics/`) to be confirmed against nsmd.
- The NVLink endpoint record probes every `gpu` `NvDevice` of generation `vr`.
  It is correct only because the file is installed on HGX-R alone; a platform
  with two fabrics, or GPUs outside the fabric, needs a narrower probe.
- The develop fabric configuration also linked the switch temperature and power
  sensors to the fabric (reverse-only `fabric` associations). They are left to
  nsmd, which names those sensors; to be confirmed against Redfish.
- The NVSwitch board records still carry `PortName0`/`PortName1` for the PLDM
  port sensors 5572 and 5573, the same port role information as `NVLinkPorts`;
  to move once pldm can read it from the fabric file.
- The three relations listed at the end of section 4 are not changed here.
