// The Conditions page: the shared condition table's scripts' conditions, zone and terrain groups and debug samples
// (ConditionsEditor.tsx).

import type { ToolModule } from "../types.ts";
import { ConditionsEditor } from "./ConditionsEditor.tsx";
import "./conditions.css";

const module: ToolModule = {
  kind: "tool",
  id: "conditions",
  title: "Conditions",
  icon: "🔀",
  section: "editors",
  order: 8.7,
  requires: ["res/paperwhite2/conditions/condition.schema.json#/$defs/rule_set",
    "res/paperwhite2/conditions/condition.schema.json#/$defs/zone_groups",
    "res/paperwhite2/conditions/condition.schema.json#/$defs/terrain_groups"],
  View: ConditionsEditor,
};

export default module;
