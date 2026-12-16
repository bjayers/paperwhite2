// The Item page: an item's file as the generic form shows it, and for a berry a Flavours section above it
// (res/paperwhite2/berry_flavours.json: its strengths in the five flavours, with the bag's chart as a preview).

import type { DataViewModule, DataViewProps } from "../types.ts";
import schemaForm from "../schema-form/module.tsx";
import { FlavoursSection } from "./FlavoursSection.tsx";
import { isBerryConstant, itemConstant } from "../../../shared/berryFlavours.ts";
import "./items.css";

const ITEM_SCHEMA = "res/items/item.schema.json";

function ItemView(props: DataViewProps) {
  const berry = itemConstant(props.doc.path);
  const Generic = schemaForm.View;
  return (
    <>
      {berry && isBerryConstant(berry) && <FlavoursSection berry={berry} />}
      <Generic {...props} />
    </>
  );
}

const module: DataViewModule = {
  kind: "data",
  id: "item",
  title: "Item",
  handles: (type) => (type.schema === ITEM_SCHEMA ? 2 : 0),
  View: ItemView,
};

export default module;
