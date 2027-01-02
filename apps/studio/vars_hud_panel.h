#ifndef MATHOT_STUDIO_VARS_HUD_PANEL_H
#define MATHOT_STUDIO_VARS_HUD_PANEL_H

#include "studio.h"
#include <stdbool.h>

/**
 * @brief Renders the Variables authoring panel (`MtVarStore` /
 * `mathot-vars-v1`).
 *
 * Supports creating typed variables (`BOOL`, `INT64`, `FLOAT`, `STRING`) with
 * explicit scope (`PROJECT`, `SCENE`, `NODE`) and persistence (`persistent`),
 * plus editing initial/current values, renaming (preserving stable IDs), scope
 * migration, and deletion with single-step Undo/Redo.
 *
 * @param s Active Studio state.
 * @param rx Left X of the panel body.
 * @param ry Top Y of the panel body (below Systems sub-tabs).
 * @param rw Available width.
 * @param rh Available height.
 */
void studio_vars_panel_draw(Studio *s, float rx, float ry, float rw, float rh);

/**
 * @brief Renders the HUD Bindings panel (`MtHudBindBank` / `mathot-ui-v2`).
 *
 * Provides widget authoring, typed binding controls (`Text`/`{value}`, `Bar`
 * range, `Visible` mode), live evaluated preview, and non-color broken or
 * type-mismatched binding diagnostics with one-click repair.
 *
 * @param s Active Studio state.
 * @param rx Left X of the panel body.
 * @param ry Top Y of the panel body (below Systems sub-tabs).
 * @param rw Available width.
 * @param rh Available height.
 */
void studio_hud_panel_draw(Studio *s, float rx, float ry, float rw, float rh);

/**
 * @brief Dispatches Variables (`VAR_*`) and HUD Binding (`HUD_BIND_*`) actions.
 *
 * @param s Active Studio state.
 * @param h Activated hit record.
 * @return True if `h.action` was handled by this module, false otherwise.
 */
[[nodiscard]] bool studio_vars_hud_activate(Studio *s, Hit h);

/**
 * @brief Creates a new variable using the current draft type/scope/persist.
 *
 * Rejects `MT_VAR_SCOPE_NODE` cleanly without mutating `s->var_store` when no
 * scene object is selected. Records Undo/Redo history and synchronizes HUD
 * bindings on success.
 *
 * @param s Active Studio state.
 * @param out_id Optional pointer receiving the assigned stable variable ID.
 * @return True on success, false if rejected or at capacity.
 */
[[nodiscard]] bool studio_vars_panel_add(Studio *s, uint64_t *out_id);

/**
 * @brief Repairs the first broken or type-mismatched binding in
 * `MtHudBindBank`.
 *
 * Rebinds missing variable IDs or mismatched types to a compatible variable in
 * `s->var_store` (or converts visibility mode / removes unrepairable broken
 * bindings), records Undo/Redo history, and re-evaluates HUD bindings.
 *
 * @param s Active Studio state.
 * @return True if a broken binding was repaired, false otherwise.
 */
[[nodiscard]] bool studio_hud_panel_repair(Studio *s);

/**
 * @brief Pushes broken/type-mismatched HUD binding diagnostics into Console.
 *
 * @param s Active Studio state.
 */
void studio_diagnose_hud_bindings(Studio *s);

#endif
