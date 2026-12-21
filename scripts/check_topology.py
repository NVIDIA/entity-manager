#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Structural check of platform topologies.

Every file named *topology*.json under a configurations/<vendor>/platform/
folder is a starting view. From it the check builds the graph of records EM
would load from the EM files alone, the same way EM does:

- records of the view whose probe is TRUE, and the records they FOUND;
- then, repeatedly, every record of the repository whose probe is satisfied
  by what the graph publishes: FOUND('<name>') of a record in the graph, or
  xyz.openbmc_project.Configuration.<Type>({...}) of an expose in the graph.
  Each match is expanded with the matched object's properties (and those of
  its nested objects) and the $Platform.* variables, as EM does.

A probe term on anything EM does not publish (FruDevice, inventory, other
daemons) is not evaluated: the record is outside the graph, not an error.

Records of a view selected by such an outside probe (a FRU) are taken as
present; records with different outside probes are alternatives and each
gets its own graph.

Checks (all errors). Each one judges only what the EM files decide, so a
platform that relies on another daemon, a FRU-probed card or a future
design is not failed:
- FOUND('<name>') names a record of the repository; every probe parses.
- A $Platform.<name> that some file uses has one value in a graph.
- Every NvBoard is matched by a board record's NvBoard probe term, and
  every NvDevice by an entity record's NvDevice probe term (Kind,
  Generation, ...). Only that term is judged, not the rest of the probe.
- BridgedProcessors, Transport Bridge, the NVLink fabric devices,
  PLDM_Policy Devices and NSM_Policy Policy[].Devices name an NvDevice declared somewhere in the
  repository; an NSM_Policy/PLDM_Policy Kind is a kind declared somewhere
  in the repository.

The check passes when no graph has an error.

Not checked, because it can be valid on a platform: a ParentChassis or an
association target (a daemon may create the object); unresolved $variables
(EM drops them, and a new property may come with a later platform); name
and EID uniqueness (the install list chooses between alternative files,
which this check does not read).
"""

import argparse
import glob
import json
import os
import re
import sys
from collections import defaultdict

CONFIG_IFACE = "xyz.openbmc_project.Configuration."
VAR_RE = re.compile(r"\$([A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)?)")
MATH = set("+-*/%")


# --------------------------------------------------------------------------
# loading


def strip_comments(text):
    out, i, n, in_str = [], 0, len(text), False
    while i < n:
        c = text[i]
        if in_str:
            out.append(c)
            if c == "\\":
                out.append(text[i + 1])
                i += 2
                continue
            if c == '"':
                in_str = False
        elif c == '"':
            in_str = True
            out.append(c)
        elif text.startswith("//", i):
            while i < n and text[i] != "\n":
                i += 1
            continue
        elif text.startswith("/*", i):
            i = text.find("*/", i) + 2
            continue
        else:
            out.append(c)
        i += 1
    return "".join(out)


class Record:
    def __init__(self, path, index, data):
        self.path = path
        self.index = index
        self.data = data
        self.name = data.get("Name", "")
        self.probe = probe_text(data.get("Probe", ""))
        self.tokens = lex_probe(self.probe)

    def where(self):
        return "%s [%s]" % (self.path, self.name)


def probe_text(probe):
    if isinstance(probe, list):
        return " ".join(probe)
    return probe


def load_records(root):
    records = []
    for path in sorted(glob.glob(os.path.join(root, "**", "*.json"), recursive=True)):
        try:
            with open(path) as f:
                data = json.loads(strip_comments(f.read()))
        except (ValueError, OSError):
            continue  # schema check reports bad files
        rel = os.path.relpath(path, root)
        for i, rec in enumerate(data if isinstance(data, list) else [data]):
            if isinstance(rec, dict) and "Probe" in rec:
                records.append(Record(rel, i, rec))
    return records


# --------------------------------------------------------------------------
# probes


def lex_probe(text):
    """Tokens: ('TRUE'|'FALSE'|'AND'|'OR'|'MATCH_ONE', None),
    ('FOUND', name), ('DBUS', (iface, match dict))."""
    tokens, i = [], 0
    while i < len(text):
        if text[i].isspace():
            i += 1
            continue
        m = re.match(r"FOUND\(\s*'([^']*)'\s*\)", text[i:])
        if m:
            tokens.append(("FOUND", m.group(1)))
            i += m.end()
            continue
        m = re.match(r"(TRUE|FALSE|AND|OR|MATCH_ONE)\b", text[i:])
        if m:
            tokens.append((m.group(1), None))
            i += m.end()
            continue
        m = re.match(r"([A-Za-z0-9_.]+)\(", text[i:])
        if m:
            depth, j = 0, i + m.end() - 1
            while j < len(text):
                if text[j] == "(":
                    depth += 1
                elif text[j] == ")":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            if j >= len(text):
                tokens.append(("BAD", text[i:]))
                break
            body = text[i + m.end(): j].replace("'", '"').replace("\\", "\\\\")
            try:
                match = json.loads(body) if body.strip() else {}
            except ValueError:
                tokens.append(("BAD", text[i: j + 1]))
                break
            tokens.append(("DBUS", (m.group(1), match)))
            i = j + 1
            continue
        tokens.append(("BAD", text[i:]))
        break
    if not any(kind == "BAD" for kind, _ in tokens):
        bad = probe_order_error(tokens)
        if bad:
            tokens.append(("BAD", bad))
    return tokens


def probe_order_error(tokens):
    """Terms and AND/OR must alternate, starting and ending with a term;
    MATCH_ONE may only close the probe."""
    want_term = True
    for n, (kind, _) in enumerate(tokens):
        if kind == "MATCH_ONE":
            if want_term or n != len(tokens) - 1:
                return "MATCH_ONE must follow the last term"
            continue
        is_op = kind in ("AND", "OR")
        if is_op == want_term:
            return "expected a term" if want_term else "expected AND or OR"
        want_term = is_op
    if want_term:
        return "probe ends without a term" if tokens else "empty probe"
    return None


def match_value(pattern, value):
    if isinstance(pattern, str):
        if not isinstance(value, str):
            value = json.dumps(value)
        try:
            return re.search(pattern, value) is not None
        except re.error:
            return False
    if isinstance(pattern, bool) or isinstance(value, bool):
        return pattern == value
    if isinstance(pattern, (int, float)) and isinstance(value, (int, float)):
        return pattern == value
    return pattern == value


def eval_probe(record, graph):
    """Returns None if the probe is not satisfied by the graph, else the list
    of matched objects (an empty dict stands for a probe without D-Bus terms)."""
    result, op, matched, have_dbus, match_one = None, None, [], False, False
    for kind, val in record.tokens:
        if kind in ("AND", "OR"):
            op = kind
            continue
        if kind == "MATCH_ONE":
            match_one = True
            continue
        if kind == "TRUE":
            cur = True
        elif kind == "FALSE":
            cur = False
        elif kind == "FOUND":
            cur = val in graph.found
        elif kind == "DBUS":
            iface, match = val
            have_dbus = True
            cur = False
            if match is not None and iface.startswith(CONFIG_IFACE):
                typ = iface[len(CONFIG_IFACE):]
                for obj in graph.objects.get(typ, []):
                    if all(k in obj.props and match_value(p, obj.props[k])
                           for k, p in match.items()):
                        matched.append(obj)
                        cur = True
        else:
            return None
        if result is None:
            result = cur
        elif op == "AND":
            result = result and cur
        else:
            result = result or cur
    if not result:
        return None
    if not have_dbus or not matched:
        return [None]
    return matched[:1] if match_one else matched


# --------------------------------------------------------------------------
# template substitution (EM's templateCharReplace)


def to_text(v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, float) and v.is_integer():
        return str(int(v))
    if isinstance(v, (list, dict)):
        return json.dumps(v)
    return str(v)


def to_int(v):
    try:
        return int(float(v))
    except (TypeError, ValueError):
        return 0


def apply_math(number, words):
    used = 0
    while used + 1 < len(words) and words[used] in MATH:
        try:
            rhs = int(words[used + 1])
        except ValueError:
            break
        op = words[used]
        if op == "+":
            number += rhs
        elif op == "-":
            number -= rhs
        elif op == "*":
            number *= rhs
        elif op == "/":
            number = int(number / rhs) if rhs else number
        elif op == "%":
            number = number % rhs if rhs else number
        used += 2
    return number, words[used:]


def subst_str(s, variables):
    """variables: list of (name, value), longest names first."""
    changed = True
    guard = 0
    while changed and "$" in s and guard < 50:
        changed, guard = False, guard + 1
        low = s.lower()
        for name, value in variables:
            key = "$" + name.lower()
            pos = low.find(key)
            if pos < 0:
                continue
            end = pos + len(key)
            if pos == 0 and end == len(s):
                return value  # whole-value substitution keeps the type
            if end + 1 < len(s) and s[end] == " " and s[end + 1] in MATH:
                words = s[end + 1:].split(" ")
                number, rest = apply_math(to_int(value), words)
                s = s[:pos] + str(number) + ("" if not rest else " " + " ".join(rest))
            else:
                s = s[:pos] + to_text(value) + s[end:]
            changed = True
            break
    if re.fullmatch(r"-?\d+", s.strip() or "x"):
        return int(s)
    return s


def subst(value, variables):
    if isinstance(value, str):
        return subst_str(value, variables)
    if isinstance(value, list):
        return [subst(v, variables) for v in value]
    if isinstance(value, dict):
        out = {}
        for k, v in value.items():
            nk = subst_str(k, variables)
            out[nk if isinstance(nk, str) else str(nk)] = subst(v, variables)
        return out
    return value


# --------------------------------------------------------------------------
# graph


class Obj:
    """One published configuration object (an expose of a record)."""

    def __init__(self, typ, props, variables, inst):
        self.typ = typ
        self.props = props  # Configuration.<Type> interface: no nested objects
        self.variables = variables  # what a record probing it can use
        self.inst = inst
        self.name = props.get("Name", "")


class Instance:
    def __init__(self, record, source, data):
        self.record = record
        self.source = source  # matched Obj or None
        self.data = data
        self.name = data.get("Name", "")


def object_variables(expose):
    """Properties of the interface and of its nested object interfaces; the
    first definition wins, interfaces in name order (Type first)."""
    out = {}
    top = {k: v for k, v in expose.items()
           if not isinstance(v, dict)
           and not (isinstance(v, list) and v and isinstance(v[0], dict))}
    for k, v in top.items():
        out.setdefault(k, v)
    nested = []
    for k, v in expose.items():
        if isinstance(v, dict):
            nested.append((k, [v]))
        elif isinstance(v, list) and v and isinstance(v[0], dict):
            nested.append((k, v))
    for _, items in sorted(nested):
        for item in items:
            for k, v in item.items():
                if not isinstance(v, (dict, list)) or (
                        isinstance(v, list) and not (v and isinstance(v[0], dict))):
                    out.setdefault(k, v)
    return top, out


def external_only(rec):
    """A probe on something EM does not publish (a FRU, another daemon)."""
    kinds = {k for k, _ in rec.tokens}
    return "FOUND" not in kinds and any(
        k == "DBUS" and not v[0].startswith(CONFIG_IFACE) for k, v in rec.tokens) \
        and not any(k == "DBUS" and v[0].startswith(CONFIG_IFACE) for k, v in rec.tokens)


def view_variants(view, records):
    """The records of a view selected by an outside probe are taken as
    present; records with different outside probes are alternatives (one
    platform each), so each gets its own graph."""
    probes = sorted({r.probe for r in records if r.path == view and external_only(r)})
    return probes or [None]


class Graph:
    def __init__(self, view, records, by_name, variant=None):
        self.view = view
        self.variant = variant
        self.records = records
        self.by_name = by_name
        self.platform_vars = {}
        self.platform_conflicts = []

    def build(self):
        seeds = self.seed_records()
        # first pass to learn the platform variables, second to expand
        self.expand(seeds, {})
        self.platform_vars, self.platform_conflicts = self.collect_platform_vars()
        self.expand(seeds, self.platform_vars)

    def seed_records(self):
        seeds, todo, seen = [], [r for r in self.records if r.path == self.view], set()
        while todo:
            rec = todo.pop()
            if id(rec) in seen:
                continue
            seen.add(id(rec))
            kinds = {k for k, _ in rec.tokens}
            if kinds <= {"TRUE"} or (self.variant is not None and rec.path == self.view
                                     and rec.probe == self.variant):
                seeds.append(rec)
                continue
            if "DBUS" in kinds and rec.path == self.view:
                continue  # reached forward if the graph publishes it
            for kind, val in rec.tokens:
                if kind == "FOUND":
                    todo.extend(self.by_name.get(val, []))
        return seeds

    def expand(self, seeds, platform_vars):
        self.instances, self.objects, self.found = [], defaultdict(list), set()
        done = set()
        pvars = [("Platform." + k, v) for k, v in platform_vars.items()]
        pending = list(seeds)
        candidates = [r for r in self.records
                      if {k for k, _ in r.tokens} - {"TRUE"} and r not in seeds]
        progress = True
        while progress:
            progress = False
            for rec in pending:
                self.instantiate(rec, [None], pvars, done)
            pending = []
            for rec in candidates:
                sources = eval_probe(rec, self)
                if sources is None:
                    continue
                if self.instantiate(rec, sources, pvars, done):
                    progress = True

    def instantiate(self, rec, sources, pvars, done):
        added = False
        for src in sources:
            key = (id(rec), id(src))
            if key in done:
                continue
            done.add(key)
            variables = list(src.variables.items()) if src else []
            variables += pvars
            variables.sort(key=lambda kv: -len(kv[0]))
            data = subst(rec.data, variables)
            inst = Instance(rec, src, data)
            self.instances.append(inst)
            self.found.add(rec.name)
            self.found.add(inst.name)
            key_name = (
                "PlatformExposes"
                if data.get("Type") in ("Platform", "PlatformPolicy")
                else "Exposes"
            )
            for expose in data.get(key_name, []) or []:
                if isinstance(expose, dict) and isinstance(expose.get("Type"), str):
                    top, allv = object_variables(expose)
                    self.objects[expose["Type"]].append(
                        Obj(expose["Type"], top, allv, inst))
            added = True
        return added

    def collect_platform_vars(self):
        values, conflicts = {}, []
        for inst in self.instances:
            if inst.data.get("Type") != "Platform":
                continue
            for k, v in inst.data.items():
                if k in ("Name", "Type", "Probe") or isinstance(v, (dict, list)):
                    continue
                if k in values and values[k][0] != v:
                    conflicts.append((k, values[k], (v, inst)))
                values.setdefault(k, (v, inst))
        return {k: v for k, (v, _) in values.items()}, conflicts


# --------------------------------------------------------------------------
# checks


# Types whose every object must be matched by a record: an NvBoard by its
# board file, an NvDevice by its entity file.
CONTRACT_TYPES = ("NvBoard", "NvDevice")


def probe_matches(obj, typ, records):
    """Whether some record's Configuration.<typ>({...}) term matches obj.
    Only that term is judged; the rest of the probe (FOUND of a FRU-probed
    record, other daemons' objects) may hold outside what the files show."""
    for rec in records:
        for kind, val in rec.tokens:
            if kind != "DBUS" or val[0] != CONFIG_IFACE + typ or val[1] is None:
                continue
            if all(k in obj.props and match_value(p, obj.props[k])
                   for k, p in val[1].items()):
                return True
    return False


def check_graph(g, records, repo):
    errors = []

    def err(where, msg):
        errors.append("%s: %s" % (where, msg))

    # $Platform.<name> used somewhere but given two values in one graph
    for k, (v1, i1), (v2, i2) in g.platform_conflicts:
        if k.lower() in repo["platform_vars_used"]:
            err(i2.record.where(), "$Platform.%s = %r, already %r in %s"
                % (k, v2, v1, i1.record.where()))

    # every NvBoard has a board record, every NvDevice an entity record
    for typ in CONTRACT_TYPES:
        for obj in g.objects.get(typ, []):
            if any("$" in str(v) for v in obj.props.values()):
                continue  # not fully expanded here; cannot judge
            if not probe_matches(obj, typ, records):
                desc = ", ".join("%s=%s" % (k, obj.props[k])
                                 for k in ("Kind", "Generation", "Board", "Site")
                                 if k in obj.props)
                err(obj.inst.record.where(),
                    "%s %r (%s) matches no record" % (typ, obj.name, desc))

    # names that must be NvDevices: any NvDevice of the repository counts,
    # so a device on a FRU-probed card or another board file is accepted
    def is_device(name):
        return name in repo["device_names"] or any(
            p.fullmatch(name) for p in repo["device_patterns"])

    # a link peer may also be a switch object path,
    # fabrics/<Topology record>/Switches/<device name without its prefix>
    def is_switch_path(name):
        parts = name.split("/")
        if len(parts) != 4 or parts[0] != "fabrics" or parts[2] != "Switches":
            return False
        return parts[1] in repo["fabrics"] and any(
            d == parts[3] or d.endswith("_" + parts[3])
            for d in repo["device_names"])

    for dev in g.objects.get("NvDevice", []):
        where = dev.inst.record.where()
        for p in dev.props.get("BridgedProcessors", []) or []:
            if isinstance(p, str) and "$" not in p and not is_device(p):
                err(where, "%s BridgedProcessors %r is not an NvDevice" % (dev.name, p))
        bridge = dev.variables.get("Bridge")
        if isinstance(bridge, str) and bridge and "$" not in bridge \
                and not is_device(bridge):
            err(where, "%s Transport Bridge %r is not an NvDevice" % (dev.name, bridge))

    for typ, fields in (("NVLinkFabric", ("Switches",)), ("NVLinkPorts", ("Device",)),
                        ("NVLinkLinks", ("Device",))):
        for obj in g.objects.get(typ, []):
            names = []
            for f in fields:
                v = obj.props.get(f)
                names += v if isinstance(v, list) else [v]
            if typ == "NVLinkLinks":
                for e in obj.inst.data.get("Exposes", []):
                    if e.get("Name") == obj.name:
                        names += [l.get("PeerDevice") for l in e.get("Links", [])]
            for n in names:
                if isinstance(n, str) and "$" not in n and not (
                        is_device(n) or is_switch_path(n)):
                    err(obj.inst.record.where(), "%s %r names %r, not an NvDevice"
                        % (typ, obj.name, n))

    # policy references: a Kind or device that exists nowhere in the repository
    for inst in g.instances:
        exposes = (inst.data.get("PlatformExposes", []) or []) + \
            (inst.data.get("Exposes", []) or [])
        for e in exposes:
            if not isinstance(e, dict) or e.get("Type") not in ("NSM_Policy", "PLDM_Policy"):
                continue
            kind = e.get("Kind")
            if isinstance(kind, str) and "$" not in kind and kind not in repo["kinds"]:
                err(inst.record.where(), "%s %r Kind %r is no device kind of the "
                    "repository" % (e.get("Type"), e.get("Name"), kind))
            # PLDM_Policy Devices, and NSM_Policy Policy[].Devices (the entry's
            # device scope)
            names = list(e.get("Devices", []) or []) if e.get("Type") == "PLDM_Policy" else []
            for entry in e.get("Policy", []) or []:
                if isinstance(entry, dict):
                    names += entry.get("Devices", []) or []
            for d in names:
                if isinstance(d, str) and "$" not in d and not is_device(d):
                    err(inst.record.where(), "%s %r device %r is not an NvDevice"
                        % (e.get("Type"), e.get("Name"), d))
    return errors


def check_found_targets(records, defined_patterns):
    errors = []
    for rec in records:
        for kind, val in rec.tokens:
            if kind == "BAD":
                errors.append("%s: probe does not parse: %r" % (rec.where(), val))
            if kind == "FOUND" and not any(p and p.fullmatch(val) for p in defined_patterns):
                errors.append("%s: FOUND(%r) names no record" % (rec.where(), val))
    return errors


def template_pattern(name):
    """Pattern of the names a template name can produce; None when the name
    is only variables ($Name), which can produce any name."""
    if not VAR_RE.sub("", name).strip(" _-/"):
        return None
    parts = VAR_RE.split(name)
    # VAR_RE.split keeps group 1 at odd indexes
    rx = "".join(re.escape(p) if i % 2 == 0 else ".+" for i, p in enumerate(parts))
    return re.compile(rx)


# --------------------------------------------------------------------------


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    here = os.path.dirname(os.path.abspath(__file__))
    parser.add_argument("--configurations",
                        default=os.path.join(here, "..", "configurations"))
    parser.add_argument("views", nargs="*",
                        help="topology files to check (default: every "
                        "<vendor>/platform/*topology*.json)")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="print the size of each graph")
    args = parser.parse_args()
    root = os.path.normpath(args.configurations)

    records = load_records(root)
    by_name = defaultdict(list)
    for r in records:
        by_name[r.name].append(r)
    defined = [template_pattern(r.name) for r in records]

    views = [os.path.relpath(os.path.abspath(v), root) for v in args.views] or sorted(
        os.path.relpath(p, root) for p in glob.glob(
            os.path.join(root, "*", "platform", "*topology*.json")))

    graphs = []
    for view, variant in [(v, x) for v in views for x in view_variants(v, records)]:
        g = Graph(view, records, by_name, variant)
        g.build()
        graphs.append(g)

    # what the whole repository declares, independent of the install lists
    repo = {"device_names": set(), "device_patterns": [], "kinds": set(),
            "platform_vars_used": set(), "fabrics": set()}
    loaded = set()
    for g in graphs:
        repo["device_names"].update(o.name for o in g.objects.get("NvDevice", []))
        loaded.update(id(i.record) for i in g.instances)
    for r in records:
        # fabric names: the Topology records
        if r.data.get("Type") == "Topology" and isinstance(r.data.get("Name"), str):
            repo["fabrics"].add(r.data["Name"])
        repo["platform_vars_used"].update(
            m.lower() for m in re.findall(r"\$Platform\.([A-Za-z0-9_]+)",
                                         json.dumps(r.data), re.I))
        for e in (r.data.get("Exposes", []) or []) + (r.data.get("PlatformExposes", []) or []):
            if not isinstance(e, dict):
                continue
            # devices of records no graph loads (FRU-probed cards): by pattern
            if e.get("Type") == "NvDevice" and isinstance(e.get("Name"), str) \
                    and id(r) not in loaded:
                pat = template_pattern(e["Name"])
                if pat:
                    repo["device_patterns"].append(pat)
            if isinstance(e.get("Kind"), str) and not str(e.get("Type", "")).endswith("Policy"):
                repo["kinds"].add(e["Kind"])

    failed = 0
    vendor_dirs = {v.split(os.sep)[0] for v in views}
    scoped = [r for r in records if r.path.split(os.sep)[0] in vendor_dirs]
    found_errors = check_found_targets(scoped, defined)
    if found_errors:
        failed += 1
        print("FAIL probes of %s" % ", ".join(sorted(vendor_dirs)))
        for e in found_errors:
            print("  " + e)

    for g in graphs:
        errors = check_graph(g, records, repo)
        status = "FAIL" if errors else "PASS"
        extra = ""
        if args.verbose:
            extra = " (%d records, %d NvBoard, %d NvDevice)" % (
                len(g.instances), len(g.objects.get("NvBoard", [])),
                len(g.objects.get("NvDevice", [])))
        label = g.view
        if g.variant is not None:
            label += " [%s]" % ", ".join(sorted({i.name for i in g.instances
                                                  if i.record.path == g.view
                                                  and i.record.probe == g.variant}))
        print("%s %s%s" % (status, label, extra))
        for e in sorted(set(errors)):
            print("  " + e)
        failed += bool(errors)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
