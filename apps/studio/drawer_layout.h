#ifndef MATHOT_STUDIO_DRAWER_LAYOUT_H
#define MATHOT_STUDIO_DRAWER_LAYOUT_H

#include "studio.h"
#include <stdbool.h>

/** @brief Layout inputs for the Assets tab inside the bottom drawer. */
typedef struct {
  MtRect panel_rect;    /**< Full bottom panel rect (including tab bar). */
  float tab_bar_h;      /**< Height of the top-level 5-tab bar. */
  float folder_nav_w;   /**< Width of the left Folder Tree pane. */
  float toolbar_h;      /**< Height of the right-pane search/filter toolbar. */
  bool has_search_text; /**< True when an active search string shows clear btn.
                         */
  bool scrollable;      /**< True when asset grid needs prev/next buttons. */
  float filter_widths[3]; /**< Pixel widths for All / Sprites / Audio pills. */
} StudioDrawerAssetsSpec;

/** @brief Computed non-overlapping regions for the Assets bottom tab. */
typedef struct {
  MtRect folder_pane;       /**< Left folder tree pane (separated). */
  MtRect folder_sep;        /**< 1 px vertical separator after folder pane. */
  MtRect toolbar_rect;      /**< Top right-pane strip (filters + search). */
  MtRect toolbar_sep;       /**< 1 px horizontal separator below toolbar. */
  MtRect type_filter_rect;  /**< Bounding rect of the 3 type filter pills. */
  MtRect type_btn_rects[3]; /**< Snapped rects for All / Sprites / Audio. */
  MtRect filter_search_sep; /**< 1 px separator between filters & search. */
  MtRect search_rect;       /**< Snapped rect of the search text box. */
  MtRect search_clear_rect; /**< Snapped rect of clear 'x' (w=0 if hidden). */
  MtRect hint_rect;         /**< Optional drop hint rect (w=0 if hidden). */
  MtRect page_prev_rect;    /**< Prev-page button rect (w=0 if !scrollable). */
  MtRect page_next_rect;    /**< Next-page button rect (w=0 if !scrollable). */
  MtRect file_area_rect;    /**< Asset card grid area below toolbar. */
} StudioDrawerAssetsGeom;

/**
 * @brief Returns the active top-level bottom drawer tab for the Studio state.
 *
 * Maps legacy `show_log` and `filter` state deterministically to one of the
 * five independent tabs: Assets, Rules, Animation, Systems, or Console.
 *
 * @param s Active Studio state (NULL safely returns STUDIO_BOTTOM_TAB_ASSETS).
 * @return Active StudioBottomTab.
 */
[[nodiscard]] StudioBottomTab studio_bottom_active_tab(const Studio *s);

/**
 * @brief Switches to or collapses a top-level bottom drawer tab on user click.
 *
 * Clicking the currently visible active tab collapses the bottom panel;
 * clicking any other tab opens the bottom panel and activates that tab while
 * preserving the last Assets type filter (All/Sprites/Audio).
 *
 * @param s Active Studio state.
 * @param tab_index Target StudioBottomTab value.
 * @return True if the tab index was valid and handled, false otherwise.
 */
[[nodiscard]] bool studio_drawer_tab_activate(Studio *s, int tab_index);

/**
 * @brief Opens and focuses a specific top-level bottom drawer tab directly.
 *
 * Unlike click-activation, keyboard selection (`Alt+1..5`) always ensures the
 * bottom drawer is visible and switches directly to the target tab.
 *
 * @param s Active Studio state.
 * @param tab Target bottom tab.
 * @return True if valid and applied, false otherwise.
 */
[[nodiscard]] bool studio_drawer_tab_select(Studio *s, StudioBottomTab tab);

/**
 * @brief Computes non-overlapping snapped rectangles for the Assets tab.
 *
 * Strictly separates the left folder tree, right top type-filter group,
 * right top search box, optional drop hint / pagination controls, and the
 * lower file grid area. Leaves `*out` untouched on invalid input.
 *
 * @param spec Assets layout specification.
 * @param out Destination geometry struct.
 * @return True on valid input, false otherwise.
 */
[[nodiscard]] bool studio_drawer_assets_layout(StudioDrawerAssetsSpec spec,
                                               StudioDrawerAssetsGeom *out);

#endif
