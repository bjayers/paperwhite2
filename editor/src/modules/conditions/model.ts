// The Conditions page's model: the shared condition table's files (res/paperwhite2/conditions/, condition.schema.json,
// compiled by tools/paperwhite2/conditions.py, docs/paperwhite2/design/conditions.md): the zone groups, the terrain
// groups, the scripts' conditions and the debug menu's samples. Pure functions, so tests run them without the page.

export const DIR = "res/paperwhite2/conditions";
export const ZONE_GROUPS_PATH = `${DIR}/zone_groups.json`;
export const TERRAIN_GROUPS_PATH = `${DIR}/terrain_groups.json`;
export const SCRIPT_CONDITIONS_PATH = `${DIR}/script_conditions.json`;
export const DEBUG_SAMPLES_PATH = `${DIR}/debug_samples.json`;
/** Where the tile classes and flags are (conditions.py's FIELD_MAP_HEADER). */
export const FIELD_MAP_HEADER = "include/field/field_map.h";

/** A script condition's ID constant, as conditions.py's script header names it. */
export function scriptConstant(name: string): string {
  return `SCRIPT_CONDITION_${name.toUpperCase().replace(/[^A-Z0-9]+/g, "_").replace(/^_+|_+$/g, "")}`;
}

/** A terrain group's bit constant (conditions.py's TERRAIN_GROUP_). */
export const terrainConstant = (name: string) => `TERRAIN_GROUP_${name.toUpperCase()}`;

/** The tile classes and flags of field_map.h's lines (as api.scan gives them), in the header's order, as conditions.py's
 * tile_names() reads them. */
export function tileNames(lines: string[]): { classes: string[]; flags: string[] } {
  const classes: string[] = [];
  const flags: string[] = [];
  for (const line of lines) {
    const c = /\b(TILE_CLASS_\w+) =/.exec(line);
    if (c && !classes.includes(c[1])) classes.push(c[1]);
    const f = /#define (TILE_FLAG_\w+) /.exec(line);
    if (f && !flags.includes(f[1])) flags.push(f[1]);
  }
  return { classes, flags };
}

export interface ZoneGroup { parent?: string[]; zones?: string[] }

/** The zones a group holds: every zone whose header's parent is one of its parents, and those it lists, sorted
 * (conditions.py's zone_groups()). parents maps each zone to its header's parent. */
export function groupZones(group: ZoneGroup, parents: Map<string, string>): string[] {
  const from = new Set(group.parent ?? []);
  const zones = new Set(group.zones ?? []);
  for (const [zone, parent] of parents) if (from.has(parent)) zones.add(zone);
  return [...zones].sort();
}

/** A Map's entries with one key renamed, in place (the file keeps its order). */
export function renameKey<V>(map: Map<string, V>, from: string, to: string): Map<string, V> {
  return new Map([...map].map(([k, v]) => [k === from ? to : k, v]));
}

/** A zone group's name as the build takes it: an object key, used in conditions as zone_group. */
export const GROUP_NAME = /^[a-z][a-z0-9_]*$/;
/** A terrain group's name (condition.schema.json: ^[a-z_]{1,16}$). */
export const TERRAIN_NAME = /^[a-z_]{1,16}$/;
/** A rule's name (condition.schema.json: ^[ -~]{1,20}$). */
export const RULE_NAME = /^[ -~]{1,20}$/;

/** The rules (of any rule sets) that name a group in a condition field ("zone_group" or "terrain"), by their names. */
export function rulesNaming(ruleSets: { file: string; rules: { name: string; when?: Record<string, unknown> }[] }[],
  field: "zone_group" | "terrain", group: string): string[] {
  const out: string[] = [];
  for (const set of ruleSets) {
    for (const rule of set.rules) {
      const list = rule.when?.[field];
      if (Array.isArray(list) && list.includes(group)) out.push(`${set.file}: ${rule.name}`);
    }
  }
  return out;
}

/** The rule sets' rules with a group renamed in every condition that names it. */
export function renameInRules<R extends { when?: Record<string, unknown> }>(rules: R[], field: "zone_group" | "terrain", from: string, to: string): R[] {
  return rules.map((r) => {
    const list = r.when?.[field];
    if (!Array.isArray(list) || !list.includes(from)) return r;
    return { ...r, when: { ...r.when, [field]: list.map((g) => (g === from ? to : g)) } };
  });
}
