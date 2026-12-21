// The Roamers page: the roaming legendaries, their route graph and their icons on the C-Gear's Map (RoamersEditor.tsx).

import type { ToolModule } from "../types.ts";
import { RoamersEditor } from "./RoamersEditor.tsx";
import "./roamers.css";

const module: ToolModule = {
  kind: "tool",
  id: "roamers",
  title: "Roamers",
  icon: "🌩️",
  section: "editors",
  order: 8.6,
  requires: ["res/paperwhite2/roamers/roamers.schema.json", "res/paperwhite2/roamers/routes.schema.json"],
  View: RoamersEditor,
};

export default module;
