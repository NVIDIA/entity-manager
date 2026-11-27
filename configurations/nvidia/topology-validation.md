# Topology validation

`scripts/check_topology.py` checks that every platform topology holds
together: the boards it declares exist, every device has an entity file, and
the names that devices and policies refer to are devices that exist. It runs
in `scripts/run-ci.sh` after the schema check and fails CI on any error. There
are no warnings.

```sh
scripts/check_topology.py            # every topology
scripts/check_topology.py -v FILE    # one topology, with graph sizes
```

## How it works

Every file named `*topology*.json` in a `configurations/<vendor>/platform/`
folder is a starting point. From it the check builds the set of records EM
would load, using EM's rules: `TRUE`, `FOUND('<name>')`,
`xyz.openbmc_project.Configuration.<Type>({...})` probes (string values as
regular expressions, as EM does), and `$` variables, `$Platform.*` included.

- A probe on something EM does not publish (FRU, other daemons) is not
  evaluated. Such a record is outside the check, never an error.
- Platform records of one topology file that are selected by different FRU
  probes are alternatives; each is checked on its own.
- The install lists are not read: a record of any file in the repository
  can match.

## What is checked

| Check | Fails when |
| --- | --- |
| Probes | a probe does not parse, or `FOUND('<name>')` names no record |
| Boards | an `NvBoard` matches no board record's `NvBoard({...})` probe |
| Entities | an `NvDevice` matches no entity record's `NvDevice({...})` probe (wrong `Kind`, missing `Generation`, missing entity file) |
| Platform variables | a `$Platform.<name>` that some file uses has two values on one platform |
| Device references | `Transport.Bridge`, `BridgedProcessors`, the NVLink fabric devices, `PLDM_Policy` `Devices` or `NSM_Policy` `Policy[].Devices` name no `NvDevice` of the repository |
| Policy kinds | an `NSM_Policy` or `PLDM_Policy` `Kind` is declared by no device of the repository |

Only the `NvDevice({...})` or `NvBoard({...})` term of a probe is judged; the
rest of the probe may depend on things the files cannot show.

## What is not checked, on purpose

A check that could fail a valid platform does not belong in CI:

| Not checked | Why |
| --- | --- |
| `ParentChassis` and association targets | a daemon may create the object |
| unresolved `$` variables | EM drops them, and a new property may come with a later platform |
| unique names and EIDs | the install list chooses between alternative files (for example per BMC SoC), which the check does not read |
| what a daemon does with a record | the check reads EM files only |

## A device that no daemon needs config for

Every `NvDevice` needs an entity record. A device that daemons read straight
from `NvDevice`, with nothing for EM to add, gets an entity file without
exposes, as `recovery_erot.json` does for the ERoTs the BMC only recovers
(the HMC ERoT and the BF4 ERoT, `Kind: recovery_erot`).
