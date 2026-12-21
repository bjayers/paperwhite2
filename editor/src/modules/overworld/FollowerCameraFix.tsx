// The follower's camera fix of the zone's camera setup, in the Overworld Editor's "Zone header" beside the Camera field
// (cameraFixes.ts): the entry of res/paperwhite2/follower_camera_fixes.json for the setup the header names, or "none",
// with every field of the fixes' schema, editable, and the packer's own rules said under them. A fix belongs to the
// setup, not the zone, so it changes every zone whose header names that setup: the section lists them.

import { useEffect, useMemo, useState } from "react";
import { api } from "../../api.ts";
import { documents } from "../../documents.ts";
import { JsonFloat, fromPlain, toPlain, type JsonPath, type JsonValue } from "../../../shared/json.ts";
import { validate, type Constants, type Schema } from "../../../shared/schema.ts";
import { schemaAt, useHeld } from "../followers/DocForm.tsx";
import { BaseField, constantLabel, defaultFor, type FormContext } from "../schema-form/form.tsx";
import { CAMERAS_PATH, FIXES_PATH, fixProblems, newFix, wBuffered, zonesUsing, type CameraFix, type CameraSetup } from "./cameraFixes.ts";

const LABELS: Record<string, string> = {
  z_buffer: "Z-buffer it", near: "Near plane", scale_offset: "Scale the offset", offset_scale: "Offset factor",
  w_pull: "Pull in W", w_pull_built_in: "Pull built in", low_oval: "Low oval", zones: "Where", note: "Note",
};
const label = (key: string) => LABELS[key] ?? key.replace(/_/g, " ").replace(/^./, (c) => c.toUpperCase());

/** Every zone header's camera setup, read once. */
let headerCameras: Promise<{ zone: string; camera: unknown }[]> | null = null;
function useHeaderCameras(): { zone: string; camera: unknown }[] | null {
  const [list, setList] = useState<{ zone: string; camera: unknown }[] | null>(null);
  useEffect(() => {
    let live = true;
    headerCameras ??= api.data("res/field/zones/zone.schema.json", ["camera"])
      .then((files) => files.map((f) => ({ zone: `ZONE_${f.path.replace(/^.*\//, "").replace(/\.json$/, "").toUpperCase()}`, camera: f.data.camera })))
      .catch(() => []);
    void headerCameras.then((l) => live && setList(l));
    return () => { live = false; };
  }, []);
  return list;
}

export function FollowerCameraFix({ setup, zone, constants, onEdit }: {
  /** The camera setup the zone's header names. */
  setup: number;
  zone: string;
  constants: Constants;
  /** Told of each edit, so the editor's Save and undo take the fixes' file too. */
  onEdit(path: string): void;
}) {
  const { data, schema, error } = useHeld(FIXES_PATH);
  const cameras = useHeld(CAMERAS_PATH);
  const headers = useHeaderCameras();
  const errors = useMemo(() => (data !== null && schema ? validate(data, schema, constants) : []), [data, schema, constants]);
  const ctx: FormContext | null = useMemo(() => schema ? {
    root: schema, constants, errors,
    edit: (p: JsonPath, v: JsonValue | undefined) => { documents.edit(FIXES_PATH, p, v); onEdit(FIXES_PATH); },
    amend: (p: JsonPath, v: JsonValue | undefined) => documents.amend(FIXES_PATH, p, v),
  } : null, [schema, constants, errors, onEdit]);

  const fixes = data !== null ? (toPlain((data as Map<string, JsonValue>).get?.("fixes") ?? []) as CameraFix[]) : [];
  const index = fixes.findIndex((f) => f.setup === setup);
  const fix = index >= 0 ? fixes[index] : null;
  const setups = cameras.data !== null ? (toPlain((cameras.data as Map<string, JsonValue>).get?.("cameras") ?? []) as CameraSetup[]) : [];
  const camera = setups[setup];
  const sharing = headers ? zonesUsing(headers, setup) : [];
  const others = sharing.filter((z) => z !== zone);
  const problems = fix && cameras.data !== null ? fixProblems(fix, camera, setups.length) : [];
  const fieldSchema = schema ? schemaAt(schema, ["fixes", 0]) : null;
  const buffer = camera ? (wBuffered(camera) ? "W-buffered" : "Z-buffered") : "";

  return (
    <section className="ow-panel-box ow-section">
      <h5>Follower camera fix <span className="muted">setup {setup}{buffer ? ` (${buffer} in the original)` : ""}: {fix ? "fixed" : "none"}</span></h5>
      <p className="muted ow-note">
        How the follower's shadow oval is kept under its feet with this camera setup. The fix is the setup's, so it changes
        {others.length ? ` every zone that uses setup ${setup}: this one and ${others.length} more` : ` every zone that uses setup ${setup}`}
        {headers === null ? " (counting…)" : ""}.
      </p>
      {others.length > 0 && (
        <details className="ow-note">
          <summary className="muted">The {sharing.length} zones with setup {setup}</summary>
          <span className="muted small">{sharing.map((z) => constantLabel(z, "ZONE_")).join(", ")}</span>
        </details>
      )}
      {error ? <p className="ow-error">{FIXES_PATH}: {error}</p> : !schema || !ctx || !fieldSchema ? <p className="muted ow-note">Reading {FIXES_PATH}…</p> : !fix ? (
        <div className="ow-section-actions">
          <span className="muted">None: the setup keeps its vanilla camera and the actors' ordinary offset.</span>
          <button onClick={() => ctx.edit(["fixes"], fromPlain([...fixes, newFix(setup, sharing.map((z) => constantLabel(z, "ZONE_")).join(", ") || constantLabel(zone, "ZONE_"))]))}>
            Add a fix for setup {setup}
          </button>
        </div>
      ) : (
        <>
          <div className="ow-section-actions">
            <button onClick={() => { if (confirm(`Remove setup ${setup}'s fix? Every zone using it gets the vanilla camera back.`)) ctx.edit(["fixes"], fromPlain(fixes.filter((_, i) => i !== index))); }}>
              Remove the fix
            </button>
            <span className="muted">back to the vanilla camera for every zone with setup {setup}</span>
          </div>
          <div className="ow-condition ow-header-grid">
            {Object.keys(fieldSchema.properties ?? {}).filter((k) => k !== "setup").map((key) => (
              <FixRow key={key} name={key} index={index} property={fieldSchema.properties![key]} required={fieldSchema.required?.includes(key) ?? false}
                      value={(data as Map<string, JsonValue>).get("fixes") instanceof Array ? ((data as Map<string, JsonValue>).get("fixes") as JsonValue[])[index] : undefined}
                      ctx={ctx} errors={errors.filter((e) => e.path[0] === "fixes" && e.path[1] === index && e.path[2] === key).map((e) => e.message)} />
            ))}
          </div>
          {problems.map((p, i) => <div key={i} className="field-error">{p}</div>)}
        </>
      )}
    </section>
  );
}

function FixRow({ name, index, property, required, value: record, ctx, errors }: {
  name: string; index: number; property: Schema; required: boolean; value: JsonValue | undefined; ctx: FormContext; errors: string[];
}) {
  const path: JsonPath = ["fixes", index, name];
  const value = record instanceof Map ? record.get(name) : undefined;
  const set = () => {
    // A flag is set to true and the factor to 1.0 (absent means false and 1); the rest take the schema's default
    const types = Array.isArray(property.type) ? property.type : [property.type];
    const v = types.includes("boolean") ? true : name === "offset_scale" ? new JsonFloat(1) : defaultFor(property, ctx);
    ctx.edit(path, v);
  };
  return (
    <>
      <span className="ow-condition-label" title={name}>{label(name)}</span>
      <div className="ow-header-control">
        {value === undefined ? (
          <span className="ow-xyz"><button onClick={set}>Set it</button><span className="muted hint">left out of the file</span></span>
        ) : <BaseField schema={{ ...property, description: undefined }} value={value} path={path} ctx={ctx} />}
        {!required && value !== undefined && <button className="icon" title="Leave this field out of the file" onClick={() => ctx.edit(path, undefined)}>×</button>}
        {property.description && <div className="muted hint">{property.description}</div>}
        {errors.map((e, i) => <div key={i} className="field-error">{e}</div>)}
      </div>
    </>
  );
}
