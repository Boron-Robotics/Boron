# UI / UX & Design System Specification: `Boron`

> **Authoritative visual references (two files):**
> * **[`docs/design/boron_product_ui.html`](../docs/design/boron_product_ui.html)** (product UI): every screen, menu, dialog and workflow. It decides what the app contains and where things go.
> * **[`docs/design/boron_component_library_design_system.html`](../docs/design/boron_component_library_design_system.html)** (component library): design tokens and every reusable UI element. It decides how each element looks. It is a reference for building the app, **not a page in the app**.
>
> If the two disagree on a size, the product UI wins. Find things by CSS selector or section heading, not by line number.
>
> **Before writing any UI, follow the [Design Rules](#design-rules) below.**

---

## Design Rules

These apply to every screen, panel and dialog in `studio/`:

1. **Use shared components.** Build screens from `studio/ui/components.h` (listed in section 3). Look there before drawing anything by hand.
2. **Share what repeats.** When a second panel needs the same pattern, move it into `studio/ui/`, add a test in `tests/test_ui_components.cpp`, and list it in section 3.
3. **Colours come from `tokens.h`.** No hex or RGB values in panels. Text on coloured buttons and node headers is `TextOnColor`.
4. **Text goes through `typography.h`.** Pick a `TextVariant` and `TextTone` instead of pushing fonts.
5. **Spacing uses the scale:** `SpaceXs` 4, `SpaceSm` 6, `SpaceMd` 8, `SpaceLg` 12, `SpaceXl` 18, `Space2Xl` 24. Use it for padding and gaps, with `ui::Gap(...)` for vertical space. Pick the nearest step instead of a value in between.
6. **Sizes used by more than one place are tokens:** bar heights, panel widths, corner radii (`RadiusXs` to `RadiusGroup`). Use the token, never a copy of its number. A size that only one component needs stays inside that component.
7. **Menus use `ui::MenuBarMenu`, `ui::ContextMenu` or `ui::MenuPopup`,** filled with `ui::MenuItem`. Do not call `ImGui::BeginPopup` or `ImGui::MenuItem` in panels.
8. **Toolbars and top bars use `ui::DrawBar`.**
9. **Text fields:** `ui::TextField` for names and paths, `ui::SearchInput` only for searching, `ui::PropertyString` in the Inspector.
10. **Icons are Tabler SVGs** drawn with `ui::DrawIcon`. Never draw an icon in code.
11. **`tokens.h` wins over the HTML files on size.** The app is deliberately a little larger to suit its fonts.
12. **Texts live in `assets/text/en.json`**, grouped by screen, and are read with `core::Say("screen.name", {{"now", value}})`. The code decides when a text appears and rounds the numbers, the file decides how it reads. Labels, buttons and tooltips without values use `core::Word("setting.crash")`. A name that is shown in several places has one key, also in `assets/help/settings.json`. Names the user can change, units, and names that end up in files or generated code (`PPO`, `Linear`) stay in the code.
    * Write whole sentences with named `{placeholders}`; never join pieces of a sentence in code. A text that depends on a number has `one` and `other`, chosen by the value named `count`.
    * Write the key out in the call. `tests/test_text.cpp` finds every call and checks that its text exists, that all values are given and that no text is left over.
    * Not in it: names saved in projects, file formats, generated code, the files of an exported brain, and what is written to logs.
13. **`Esc` closes every dialog like its close icon** (`ui::ModalCard` does it). A list that is open in it, or a field being edited, comes first. So closing must never lose work.
14. **Buttons stay in place** when a click changes what they say or what is above them. `ui::ButtonWidth` gives the width of the longest text.

**Older code that does not follow these yet.** Fix it when you work on that screen, and do not copy it:
* Messages about files, import, export and setting up Python, and what the Python scripts say, are still written in the code. They move when that part is worked on.
* Some gaps are off the scale (such as 3, 10, 14, 16 and 20), mostly on the Welcome screen.
* Content Browser arrows and the blueprint zoom buttons use letters or symbols instead of icons.
* The Content Browser list, "Unsaved changes", "Unsaved Changes Found" and "Take it out of the robot?" prompts, and centred empty messages are built by hand.

---

## 1. Master Section Map

### A. Screens (product UI)

| Screen | Key CSS / DOM Selectors | C++ Implementation Target |
| :--- | :--- | :--- |
| **App shell** (title bar, menus, mode pills, status bar) | `#app-shell`, `.menu-trigger`, `.mode-pills`, `#hw-readout` | `studio/workspace.h`, `studio/main.cpp` |
| **Project Hub** | `#screen-hub`, `.hub-sidebar`, `.hub-nav`, `.filter-bar`, `.proj-grid`, `.proj-card`, `.proj-dashed` | `studio/panels/welcome_panel.h` |
| **Edit Mode** | `#screen-edit`, `.hierarchy`, `.dock-tab-bar`, `.vp-hud`, `.float-tools`, `.inspector`, `.mask-row` | `studio/panels/hierarchy_panel.h`, `studio/panels/scene_panels.h`, `studio/view/viewport.h` |
| **Content Browser** (in Edit Mode) | `#cb-dock`, `.cb-tree`, `.cb-toolbar`, `.cb-crumbs`, `.cb-grid`, `.cb-tile`, `.cb-table` | `studio/panels/content_browser.h` |
| **AI Chat** (every screen of a project) | `#ai-chat`, `#ai-line`, `.ai-bubble`, `.ai-change`, `.ai-prompt` | `studio/panels/chat_panel.h`, `studio/dock/panel_dock.h` |
| **NN Blueprint** (center tab in Edit Mode) | `#view-blueprint`, `.bp-bar`, `.bp-canvas`, `.bp-group`, `.bp-node`, `.pin-row` | `studio/panels/blueprint_panel.h` (groups, custom code and compiling are planned) |
| **Preview Mode** | `#screen-preview`, `.mini-bp` | `studio/panels/preview_panel.h`, `studio/preview.h` (the mini Blueprint is planned) |
| **Train Mode** | `#screen-train`, `.watch-bar`, `.watch-grid`, `.watch-view`, `.playback`, `.train-right` | `studio/panels/train_panel.h`, `studio/panels/watch_view.h` |
| **Add 3D Model dialog** | `#import-modal` | `studio/panels/model_panel.h` |
| **Package, Export & Reuse dialog** | `#export-modal`, `.tree-box`, `.exp-grid`, `.reuse-item` | `studio/panels/export_panel.h`, `studio/package.h` |
| **Export Brain dialog** | `#brain-modal` | `studio/panels/export_brain_panel.h` |
| **Connect Brain dialog** | `#connect-modal` | `studio/panels/connect_brain_panel.h` |
| **Node code and reward script dialogs** | `#code-modal`, `#reward-modal`, `.code-shell`, `.banner-err`, `.banner-ok` | planned |

### B. Component library sections

| Section | C++ Implementation Target |
| :--- | :--- |
| 1. Foundations (tokens, typography, radii, spacing) | `studio/ui/tokens.h`, `typography.h`, `theme.h` (`tests/test_tokens.cpp`) |
| 2. Chrome & Navigation, 3. Buttons, Badges & Chips, 4. Inputs & Controls | `studio/ui/components.h` |
| 5. Hierarchy & Content Browser | `studio/ui/components.h` (rows, tiles, breadcrumbs, icons) |
| 6. Blueprint & Code Editor, 7. Telemetry, Overlays & Feedback | `studio/ui/components.h` (pins, banners, scrubber, toast); the rest is planned |

---

## 2. Design Tokens Specification (`studio/ui/tokens.h`)

Matches the `:root` variables of both design files. `BgProto` is only used by the component library page:

### A. Color Palette
* **UI Chrome:**
  * `BgProto`: `#0D1014` | `BgVoid` (Void / Base): `#13161B` | `BgPanel` (Panel Surface): `#1B1F27`
  * `BgViewport` (Viewport Clear): `#202630` | `BgElevated` (Elevated Frame): `#232933` | `BgHover` (Hover Fill): `#2F3744`
  * `Border` (Hairline): `#323A47` | `BorderHover`: `#465062` | `GridMinor`: `#262C36` | `GridMajor`: `#384150`
  * `TextPrimary`: `#E6EAF0` | `TextSecondary`: `#8E98A8` | `TextDisabled`: `#586272`
* **Modes & Status:**
  * `Accent` (Primary / Edit Mode): `#3B8EEA` | `AccentHover`: `#55A2F6` | `AccentPressed`: `#2872C6`
  * `Success` (Preview Mode / Positive Reward): `#2EC486`
  * `Warning` (Train Mode / Live Watch): `#F0A830`
  * `Danger` (Error / Crash / Kill Zone): `#E55353`
* **Blueprint Node Categories:**
  * *Inputs:* Header `#1F7A8C`, Pin `#38B6CC`
  * *Core Layers:* Header `#2E5FA8`, Pin `#5C93E8`
  * *Activations:* Header `#2D7D5B`, Pin `#52C290`
  * *Custom Python:* Header `#7A4BB8`, Pin `#B082F0`
  * *Engine Outputs:* Header `#B85A2B`, Pin `#EB824B`
  * *Groups:* Trainable fill `rgba(59, 142, 234, 0.08)` (`1px solid #3B8EEA`), Frozen fill `rgba(92, 118, 141, 0.14)` (`1px dashed #5C768D`, frozen node header `#46596B`)
* **Viewport Overlays & Telemetry:**
  * `ForceVectors`: `#F5B942` | `WindStreak`: `rgba(138, 200, 255, 0.40)` | `SensorRay`: `rgba(56, 182, 204, 0.35)` | `ValueLoss`: `#A675E8` | `RadarRecede`: `#65B4F0`
* **Code Editor Syntax:**
  * `CodeGutter`: `#101318` | `CodeCurrentLine`: `#1E242E` | `CodeKeywords`: `#C792EA` | `CodeBuiltins`: `#5CCFE6`
  * `CodeStrings`: `#7BD88F` | `CodeNumbers`: `#F78C6C` | `CodeComments`: `#677385` | `CodeErrorFill`: `rgba(229, 83, 83, 0.25)`

### B. Typography Scale & Weights (`studio/ui/typography.h`)
* **Font Stacks:**
  * Sans (`--font-sans`): the system font first (`-apple-system` / SF Pro on macOS), then `"Segoe UI"`, `Inter`.
  * Mono (`--font-mono`): `"SF Mono"`, `"JetBrains Mono"`, `"Cascadia Code"`, `Menlo`, `Consolas`.
* **Standard Text Variants:**
  * `Body` (`12px`, weight `400`, sans) — default UI body copy.
  * `Control` (`11px`, weight `600` default `--btn-weight`, sans, `0 1px 0 rgba(0,0,0,0.45)` text shadow on dark buttons) — buttons, mode pills, panel headers (`.panel-hdr`).
  * `Label` (`11px`, weight `400`, sans, `TextSecondary`) — inspector property `.lbl`, subtitles.
  * `TreeItem` (`11.5px`, weight `400`, sans) — hierarchy `.tree-row` and toast copy.
  * `CardTitle` (`10px`, weight `700`, sans, uppercase, `+0.55px` letter-spacing, `TextSecondary`) — `.card-title`.
  * `HeadingSm` (`12.5px`, weight `600`–`700`, sans) — `.proj-name`, `.modal-hdr`, window title.
  * `HeadingLg` (`16px`, weight `700`, sans) — top-level section headers.
  * `MonoChip` (`10px`, weight `600`, mono) — `.chip`, `.pin-row`, `.wt-btn`.
  * `MonoValue` (`10.5px`–`11px`, weight `400`, mono) — `.val`, `.input`, status bar, `.hw-readout`, `.scrub-readout`.
  * `MonoCode` (`12px`, weight `400`, mono, `1.55` line height) — `#code-modal` Python editor.

### C. UE4 Slate Chrome & Geometry Metrics
* **Radii:** `2px` (slider track/thumb, `.t-dot`), `3px` (`.btn`, `.input`, `.chip`, `.card-box`, `.hud-pill`), `4px` (`.mode-pills`, `.proj-card`, `.bp-node`), `5px` (`.modal-card`), `6px` (`.bp-group`, `.tool-btn`), `10px` (`.glass`).
* **UE4 Bevel Mode (`ue4_bevel = true` by default):**
  * Top-to-bottom subtle sheen (`rgba(255,255,255,0.08)` $\rightarrow$ `rgba(0,0,0,0.14)`), `1px` top inner highlight (`rgba(255,255,255,0.10)`), `1px` active downward press shift (`translateY(1px)`), primary blue vertical gradient (`#4B9BF2` $\rightarrow$ `#2F7BD3`, border `#205B9E`), warning/train amber gradient (`#F6B94E` $\rightarrow$ `#D9921D`, border `#A46B0F`, dark `#13161B` text with no shadow).
* **Bar & Panel Dimensions (product UI):**
  * Heights: title bar `28px` | menu bar `38px` | status bar `24px` | `.panel-hdr`: `27px` | `.dock-tab`: `25px` | `.modal-hdr`: `35px` | `.bp-bar`: `34px`
  * Widths: `.hub-sidebar`: `220px` | `.hierarchy`: `225px` | `.inspector`: `290px` | `.train-right`: `292px`
  * `.cb-dock`: `200px` H (`.cb-tree`: `168px` W, `.cb-toolbar`: `30px` H, `.cb-tile`: `112px` min W) | `.mini-bp`: `142px` H | `.scrubber`: `138px` H (`.scrub-track`: `24px` H) | `.tool-btn`: `34x30`
* **The app is deliberately a little larger** to suit its enlarged fonts (for example menu bar `40px`, blueprint bar `38px`, panel header `31px`, Content Browser `220px`). `studio/ui/tokens.h` holds the real values; do not shrink them to match the HTML.

---

## 3. Reusable Web-Style UI Component Library (`studio/ui/components.h`)

All Studio views assemble exclusively from these tested building blocks:

0. **Project Hub:**
   * `ui::ProjectCard(id, ProjectCardProps)` — one card, always 300 x 210 (`kProjectCardSize`), for recent projects and starter templates: picture (the dimmed logo for now), title, status, one line of text, chips and an optional `stamp` in the bottom right corner. Long texts are shortened, with the full text as tooltip.
   * `ui::WrapLayout(gap)` — items side by side that keep their size; one that no longer fits starts the next line, like `flex-wrap`. Works for any item with a known width: call `Next(width)` before each.
1. **Buttons & Tool Controls:**
   * `ui::Button(label, ButtonProps)` — Variants: `Secondary` (default dark), `Primary` (blue), `Success` (green), `Warning` (amber), `Danger` (red), `ToggleOn` (translucent accent), `Ghost`; sizes: `Md` (`5px 10px`), `Sm` (`3px 8px`), `FullWidth`; respects `disabled` (`0.45` opacity) and `ue4_bevel`. `limit = {.max_length, .keep_end}` shortens labels with names in them (`DriveWheel_... Details`); the tooltip then has the full text. `FilterPills` takes the same limit.
   * `ui::GlassPanel(id, behind, body_fn)` (`glass.h`) — a floating panel of frosted glass, as large as its content. `behind` is the blurred view, from `Viewport::Behind()`; without it the panel is dark. `ui::GlassChoice(label, chosen)` is one of a few choices in it, `ui::GlassLine()` a line between two groups.
   * `ui::ToolButton(id, {.icon, .picked, .on, .tooltip})` — `34x30` button without a frame for a `GlassPanel`: a tool that can be picked (blue) or a switch (its icon turns blue). Its tooltip stands beside it.
   * `ui::ButtonGrid(id, labels, columns, active)` — `.btn-grid`: small buttons of one width in rows, with one highlighted. Returns the one that was clicked. Used for `Point Along` and the terrain brushes.
   * `ui::ChoiceButtons(id, labels, &chosen)` — `.choice-btns`: buttons side by side that move to the next line when there is no room. One or none is chosen (`-1`): a click chooses, a second click on the same one takes it back. Used for the starter templates of a new project.
   * `ui::Foldout(id, label)` — `.foldout`: a title with an arrow that opens and closes what is below it. Closed at first; returns whether it is open.
2. **Mode Switchers, Filter Bars & Bitmasks:**
   * `ui::ModePills(&active_mode)` — Segmented, centered in the menu bar: `EDIT` / `PREVIEW` / `TRAIN` pill.
   * `ui::DockTabs(id, labels, &active_index)` — `.dock-tab-bar`, the `3D Viewport` / `NN Blueprint` tabs.
   * `ui::FilterPills(id, labels, &selected_idx)` — Segmented `.filter-bar` (`All | Local | Imported`).
   * `ui::GeomGroupMaskRow(id, &mask_bits, bit_count)` — 5-button `.mask-row` (`0..4`) with teal `.on` state.
3. **Chips & Readout Pills:**
   * `ui::Chip(text, ChipTone)` — `Neutral`, `Blue`, `Teal`, `Green`, `Amber`, `Red`, `Purple`, `Orange`.
   * `ui::HwReadoutPill(text)` & `ui::HudPill(id, children_fn)` — Top-right `#hw-readout` and floating viewport `.hud-pill`.
   * `ui::ControlRow(id, {controls...}, gap)` — controls side by side, each centered on the tallest one. Use it for rows that mix heights.
4. **Panels, Cards, Dashed Action Tiles & Modals:**
   * `ui::PanelHeader(title, right_subtitle, right_chip)` — `27px` `.panel-hdr`.
   * `ui::CardBox(id, uppercase_title, children_fn)` — `#13161B` `.card-box` with `10px` uppercase `.card-title`.
   * `ui::DashedActionCard(id, size, icon, icon_col, title, subtitle)` — `.proj-dashed` dashed border card.
   * `ui::ModalCard(id, title, &open, width, body_fn, footer_fn)` — `.modal-card`.
   * `ui::HoverCard(id, right, width, body_fn)` — a small window with live contents below an item while the mouse is on either. Unlike a tooltip it can hold buttons.
   * `ui::FloatingWindow(id, title, &open, pos, size, raise, body_fn)` — `.help-win`: stays open while the user works in the rest of the studio. Dragged by its header, closed with `x` or `Esc`.
   * `ui::DrawBar(height, fill)` — the strip across the top of a panel or window. Returns its area to place the controls in.
   * `ui::AppBrand(bar, version)` — the logo at the left end of a top bar, with the version after it if given. The Project Hub shows the version; the editor does not.
   * **Menus:** `ui::MenuBarMenu` (menu bar), `ui::ContextMenu` (right-click on the item before it) and `ui::MenuPopup` (opened by hand), all filled with `ui::MenuItem`. `ui::SubMenu(label, items, disabled)` is an entry that opens a menu beside it.
   * **Logo:** `ui::AppLogo(size)` or `ui::DrawLogo(dl, center, size, color)`, always the transparent mark from `assets/brand`. Shown at 24 px in the top bar, 64 px and dimmed on project cards, 72 px in `Help > About Boron`. Never redraw it, and keep it out of the 3D view, panels and other cards. App icons are white on dark; those up to 32 px leave out the small "5".
   * `ui::SearchMenu(placeholder, items, &state)` — searchable list with groups and descriptions, used inside `ui::MenuPopup`. `ui::Tooltip(text)` shows text next to the mouse.
5. **Inspector Property Rows & Inputs:**
   * `ui::PropertyNumber(id, label, &value, NumberProps)` — every single number setting. It has two forms:
     * **Slider + field** (give a slider range) for values tuned by feel or with natural ends: angles, shares, reward weights.
     * **Field only** for values that are measured, come from a datasheet or vary hugely in size: mass, force, range, rates, batch size, learn rate, layer sizes.
     * The slider covers the usual values; typing allows a wider hard limit, shown when hovering the field. A value past the slider leaves its thumb at the end.
     * Only numbers can be typed. Pasting replaces the whole number and accepts `0.25`, `0,25`, `3e-4` and `0.25 kg` (the field's own unit); anything that is not clearly one number is ignored. `ui::PropertyVec3` follows the same paste rule.
     * When one setting limits another (Brain and Physics Rate, Mini-Batch and Batch Size, Blind Zone and Max Range), pass the other's value as the limit. Never change it silently.
   * `ui::TextField` — text without a label, for names and paths. `ui::SearchInput` is only for searching.
   * `ui::SecretField` — the same for passwords and keys. It shows dots, and what is in it cannot be copied. Never show a key that was saved, only its last 4 characters.
   * `ui::ProgressBar(share)` — a thin line that fills the width of its row.
   * `ui::ColorSelect(id, &index, options, width)` — a small choice without a label for tables, each option in its own color.
   * `ui::ShortText(variant, tone, text, max_w)` — one line, shortened to a width, with the full text as tooltip.
   * `ui::PropertyString`, `ui::PropertyInputText`, `ui::PropertySelect`, `ui::PropertyVec3`, `ui::PropertyToggle`, `ui::PropertyValue` — label with a mono `.input`/`select`/read-only `.row` controls.
   * `ui::PropertyRow(label, needs)` (`property_row.h`) — places the name and the control of all of these and of `ui::PropertyNumber`. A name that does not fit beside its control gets its own line, with the control below it; a slider then has the whole width. A name longer than the row, or beside a checkbox, is shortened with `...` and has the full one as tooltip. New kinds of rows use it too, and never place their control themselves.
   * `ui::WithRowHelp(help, rows)` — `.help-btn`: a question mark behind the label of every row that has a help text.
   * `ui::MatchRow(id, props, &index, options)` with `ui::MatchHeader` — `.match-row`: what takes the place of something else. Name and detail, an arrow, a list, and how well the choice fits. `reason` stands below the list, `tip` appears on hovering over the status.
   * `ui::ChoiceRow(id, props)` — `.choice-row`: one of several things to choose from, with a radio dot, a second line and a chip. Ones that cannot be chosen are greyed out, with the reason as tooltip.
   * `ui::ActionRow(id, props, actions)` — `.action-row`: title, chip and a second line, with buttons on the right.
   * `ui::Paragraph(variant, tone, text)` — text that wraps at the panel's edge.
   * `ui::CodeView(id, text, height)` — text to read and copy, such as code. Without a height it is as tall as its text.
6. **Navigation, Hierarchy, Assets, Blueprint & Scrubber Primitives:**
   * `ui::HubNavItem(label, active)` — `.hub-nav` with `3px` left accent bar.
   * `ui::HierarchyTreeRow(id, props)` — `.tree-row` with a `14px` type icon, tree lines (`tokens::TreeLine`), a warning icon and the eye and lock buttons, which show while the mouse is over the row or when they are on. It returns what was clicked: row, arrow, eye or lock. Several rows can be selected. Faded: it is hidden, was cut, or only leads to what a search found.
   * `ui::AssetTile(id, icon, color, name, type, selected)`, `ui::FolderTreeRow(...)`, `ui::Breadcrumbs(...)` — `.cb-tile`, `.cb-tree-item`, `.cb-crumbs` (product UI), with icons from `ui::DrawIcon`.
   * **Icons:** all icons are **Tabler Icons** (outline style, MIT, v3.61.0). Do not draw icons in code or make our own; pick one from tabler.io/icons.
     * The SVG files in use are in `assets/icons/` with Tabler's licence. They are built into the program and need no files at run time.
     * To add one, copy its SVG there and call `ui::DrawIcon(dl, "file-name", center, size, color)`. To swap an asset's icon, change `ui::AssetIconName`.
     * Icons take their colour from the design tokens and are sharp up to `ui::kIconSize` (26 px).
     * The arrow buttons of the Content Browser still use letters and should move to Tabler later. The design HTML files show the same icons.
   * `ui::HorizontalSplitter(...)` / `ui::VerticalSplitter(...)` — `.cb-splitter` / `.side-splitter`: drag bar that resizes a bottom panel or one at its left or right; double-click restores the default size.
   * `PanelDock` (`studio/dock/panel_dock.h`) — holds panels as tabs at the bottom, at the side or over the whole screen, and remembers where. A new panel goes in there and never makes its own place.
   * `ui::PromptField` (`prompt_field.h`) — `.ai-prompt`: a text field of up to six lines that wraps. `Enter` sends, `Shift+Enter` starts a new line, `Esc` leaves it and keeps the text.
   * `ui::UserBubble(id, text)`, `ui::ChangeRow(id, props)`, `ui::PromptButton(id, icon, hint, width)` (`chat.h`) — `.ai-bubble`, `.ai-change` and `#ai-line`: a message of the user, one change with its state and `Undo` or `Apply` (with a reason when the button is off), and the line that opens the chat.
   * `ui::RichText(text)` (`rich_text.h`) — `.ai-text`: text with **bold**, `code`, headings, lists and code blocks. Everything else, such as links and tables, is shown as it was written.
   * `ui::BlueprintNode(props, on_pin)` — `.bp-node` with coloured header and pin rows, and a red mark when it has a problem. It knows nothing about the canvas library, so the Preview mini-blueprint can use it too.
   * `ui::LinePlot(id, values, props)` — values over time, newest on the right. The scale grows to fit.
   * `ui::PolarScope(id, points, range_label)` — a sensor's surroundings from above, ahead is up.
   * `ui::DepthImage(id, values, columns, range_label)` — what a depth grid sees, as a picture: near is bright, nothing in range is empty.
   * `ui::PlaybackBar(id, &seconds, total)` — `.playback`: how far a recording has played, as a thin line to click or drag.
   * `ui::GridFor(count, area)` — columns and rows for equal views, so each is as large as possible.
   * `ui::BlueprintPinDot(pin_color, is_error)` — `9x9` `.pin-dot`.
   * `ui::NoticeButton(id, tone, message, action)` — `.banner-link`: a notice that can be clicked anywhere, when one window solves it. `action` names that window, such as `Connect Brain...`.
   * `ui::Notice(tone, message)` — `Ok` (green), `Warning` (amber) or `Error` (red): `.banner-ok` / `.banner-warn` / `.banner-err`. The one component for messages that stay until their reason is gone. A warning leaves the choice to the user; an error means it cannot work.
   * `ui::TrainLockBanner(...)`, `ui::ScrubberTrack(...)`, `ui::StatusBar(...)`, and `ui::ToastManager`.

---

## 4. Screen Workflows, Precision Rigging & Blueprint Feature Catalog

### A. Screens (product UI)
1. **App shell:** Native window title (`Boron — <project> [<folder>]`), then one bar with the logo, `File` / `Edit` / `View` / `Simulation` / `Help` menus, centered `EDIT` / `PREVIEW` / `TRAIN` pills and the hardware readout. `View` switches between `3D Viewport` and `NN Blueprint`, toggles the `Content Browser` and the `AI Chat`, and has `Reset Layout`. `Ask AI` at the right end opens and closes the AI chat. The status bar shows project, physics, trainer, reward, episode, crashes and success rate.
2. **Project Hub (`#screen-hub`):** Sidebar (`Recent Projects`, `Starter Templates`, `Settings`; `+ New Project`, `Open Folder...`, `Import .brn Package`), recent project cards that wrap to the window (`All | Local | Imported` filter + search), dashed `+ Create New Project` and `Import .brn Project` tiles, each on its own page: `Starter Templates` shows only the templates (`Aerial RC Flight`, `Ground Rover Maze`, `Rocket Landing`, `Walking Duck`, `Robot Arm`), with the same card and a `Starter` stamp. A new template needs one line in `kStarterTemplates`.
   * **`Create New 1-Scene Project`** (`#new-modal`): name, folder and the starters as `ChoiceButtons`. None is chosen at first, except after a click on a card in `Starter Templates`. Without one the project is flat ground with a start and a goal; there is no `Blank` starter. The suggested name follows the choice until the user types one.
   * **Settings, `Autosave` card:** how often unsaved changes are copied: `Off`, `Every 30 Seconds`, `Every Minute` (at first) or `Every 5 Minutes`.
     * The copy lies in Boron's own folder. The project itself only changes when the user saves, and saving or `Don't Save` deletes the copy.
     * It is written in the background and waits while something is dragged. The status bar then says `Unsaved, copy from 14:05`.
     * After a crash, opening the project shows `Unsaved Changes Found` with `Restore`, `Discard` and `Decide Later` (closes the project, keeps the copy). A restored state is unsaved, and `Undo` goes back to the saved one. The prompt warns when the project was saved after the copy.
     * A second window with the same project keeps no copy and says so.
   * **Settings, `Python for Training` card:** every Python on the computer, the best one first and marked `Recommended`. Only ready ones can be chosen; the others say why not. `Test` trains a small network, `Search Again` looks again, and `Add` / `Browse...` take one that was not found, or a virtual environment's folder. `Set Up Own Copy...` says what is downloaded and asks first, then shows how far it is and can be cancelled; `Remove Own Copy` deletes it, unless a training uses it.
3. **Edit Mode (`#screen-edit`):** `Hierarchy` on the left, `Inspector` on the right, and a center column with two tabs, `3D Viewport` and `NN Blueprint`.
   * **The Hierarchy is resized by its right edge**, 160 to 600 px, for trees with many levels. Preview uses the same width, and it is remembered on this computer. At least 480 px stay for the center, so a narrow window shows it narrower and a wide one brings the chosen width back.
   * **3D Viewport:** `.vp-hud` on top and the toolbox on the left (`.float-tools`, `studio/view/toolbox.h`), on glass: `Move`, `Rotate`, `Scale`, `Terrain`, then snapping and the icons of engines and sensors. The tools are listed in `studio/view/tools.cpp`.
     * **Only what is used in the view itself belongs there.** Adding things is for the Content Browser and right-click > `Add`, mirroring for right-click > `Mirror` (left to right).
     * **Snap** (magnet) makes the handles move in steps, chosen beside the button, for each tool its own. Holding Cmd/Ctrl turns it around for a moment. It is not there for `Terrain`.
     * **Folded** by the arrow on top, only the picked tool is left; a click on it opens the rest. Whether it is folded, snapping and the steps are remembered on this computer, for all projects.
   * **Engines and sensors in the 3D view:**
     * Each has a small shape (nozzle, axle, rod, housing with a lens), about 5 % of the robot's size, and a line in its direction. Shapes are only drawn: no weight, no collisions, and sensors do not see them.
     * In Edit Mode an icon floats above each one, the same as in the Hierarchy. It keeps its size, shows through the robot, and stands beside its neighbor when both are in the same place. The eye button below the tools turns the icons off.
     * Click the icon or the shape to select it. `F` moves close to it, from the 3D view and from the Hierarchy.
     * **Drag the icon** to place it: it sticks to the surface and points outward. A sensor or thruster goes onto whichever part of the robot is under the mouse, and its mirrored partner onto the other side. A hinge or piston stays on its own part, because that is the part it moves; drag its row in the Hierarchy to change that. Locked parts are left out. With Shift it keeps its direction. Dropping an engine or sensor from the Content Browser on a part does the same.
     * **When selected** it shows what it does. Thruster: the air it blows out of its nozzle at the most power it may give, as in Preview, and no arrow, because an arrow for the push points the other way than the nozzle and confuses. Hinge: its axis and an arc from `Lowest Angle` to `Highest Angle`, limits in red. Piston: how far it slides. Sensor: its rays, where they hit, the edge of what it sees, and the blind zone in red. The rays are tested against the same shapes as in the physics, at most 128 of them; with more, the Inspector says so. Training uses all.
     * A new sensor starts on the surface it looks out of. An `Accelerometer` stays in the middle of its part.
     * **`Works Like`** in the Inspector of a sensor chooses the kind of real sensor it is like, by a general name such as `Small 2D LiDAR`, never a brand. A new sensor is like the first one. `Perfect (Not Real)` has no errors, `Custom` shows after changing something. It never changes how many values the network gets.
     * A perfect sensor, as in older projects, says so in orange and offers `Make Realistic`: it adds the errors and leaves range, rate and view. `Errors` is closed at first.
     * `Finish` of an object is how sensors see it (`Normal`, `Dark`, `Shiny`, `Glass`, `Soft`). It does not change how it looks. `Sunlight` is in `Environment Fields`.
   * **Content Browser**, docked under the 3D Viewport:
     * Folder tree with item counts: `Imported`, `Engines`, `Sensors`, `Triggers`, `Environment`, `Terrains`, `Blueprints`, `Checkpoints`. `Container` and `Robot` sit at the top level. Folders inside the project's `assets/` appear under `Imported`.
     * `+ Import...`, `Save All`, `Grid` / `List`, back / forward / up, breadcrumbs and search. List columns sort. Names that are too long are shortened in the middle, so the update number of a checkpoint stays readable; the tooltip has the full name.
     * Click selects, double-click adds to the scene (or opens a folder), and dragging places the asset in the 3D view or the Hierarchy. The tile's tooltip says where a double-click will add it.
     * **Double-click** adds under the row selected in the Hierarchy; with nothing, `Environment` or `Terrain` selected it adds at the top. Several double-clicks in a row add side by side, not inside each other. A new `Robot` or `Container` is filled by what comes next.
     * **Dragging into the Hierarchy** works for every asset: above, below or inside a row, or on the empty space for the environment. A closed row opens when a drag rests on it, and the list scrolls near its edges. Triggers stay out of the robot, and engines and sensors need an object in it; a tooltip says so.
     * **Dragging into the 3D view** keeps the drop point. The asset joins `Robot` or a `Container` only when that is what is selected.
     * Clicking the empty space in the Hierarchy selects nothing.
     * App additions: resizable by its top edge (the height is remembered), List view also shows folders, and search always looks inside subfolders and also finds types, such as "engine".
   * **Hierarchy:**
     * Cmd-click (Ctrl on Windows and Linux) adds or removes a row, Shift-click selects every row in between, `Cmd/Ctrl+A` selects all listed rows and `Esc` selects nothing. In the 3D view, Shift- or Cmd/Ctrl-click does the same with objects. `Environment` and `Terrain` are only selected alone.
     * Everything selected is outlined in the 3D view, with one set of handles in the middle. It scales by one factor in all directions.
     * When something and what is inside it are both selected, the inner one goes along and is never moved or copied twice.
     * Dragging a selected row takes the whole selection, which keeps its order and its place in the world. If one of them cannot go there, none moves and a tooltip says why.
     * `Duplicate` puts a copy right below the original, in the same place, named `Wheel_2`. `Paste` goes into the selected `Container` or `Robot`, else beside what is selected. Objects keep their place in the world; engines and sensors keep their place on the object.
     * `Cut` only fades the rows until they are pasted, so moved sensors keep their wires in the brain. `Esc` takes it back.
     * Copied sensors offer the same signals but are not wired to anything. Both sides of a mirrored pair copied together are a new pair; a copy of one side has no partner.
     * `Group in Container` puts the selection into a new container where the first one was; `Ungroup` takes it apart. Things in the robot can only be grouped when they sit on the same object, so nothing changes what it is fixed to.
     * `Robot`, `Environment` and `Terrain` cannot be duplicated, cut or dragged.
     * Right-click opens `Add`, `Focus`, `Rename`, `Mirror`, `Hide`, `Lock` and the entries of the `Edit` menu; on the empty space `Add`, `Paste`, `Expand All` and `Collapse All`.
     * Up and Down select the next row (with Shift, a range), Left and Right close and open rows, `F2` renames.
     * The search field lists what matches, also in closed rows, with the rows above it faded.
     * Each action is one undo step.
     * Each type has its own icon. Lines connect a row to what it is in.
     * **Eye:** hides a row and everything inside it. Hidden things are not in the 3D view, physics, Preview, training, `.mjz` or the exported brain, as if deleted. It is a change to the project: saved, and Undo takes it back. Their wires stay in the blueprint, marked `[hidden]`. The network then has fewer inputs or outputs, so a brain trained before may not fit. `Robot`, `Environment` and `Terrain` cannot be hidden.
     * **Lock:** cannot be clicked or moved in the 3D view; clicks go through to what is behind. It can still be selected in the Hierarchy and changed in the Inspector. Kept per project on this computer like the closed rows, so Undo does not touch it.
     * On a selected row, the eye and the lock work on everything selected. On rows inside a hidden or locked one they are greyed out. Preview shows them but changes nothing.
     * **Warning icon:** a missing model file, or a problem that Preview would report, such as a part without weight. Hovering says what it is. A closed row also shows it for what is inside.
   * **Engine limits in the Inspector:** `Min Power` and `Max Power` (% of `Max Force` or `Max Torque`) say how hard and in which direction an engine may push, for every kind. `Lowest Angle` / `Highest Angle` (hinge) and `Shortest` / `Longest` (piston) say how far it may move; both the same means no limit. A hinge with limits or a piston that can push only one way gets a warning, because it may get stuck. A wheel (hinge without limits) also has `Max Speed` in rpm, 0 = no limit, with the speed on the ground below it. Preview shows the speed of a wheel in rpm. Choosing another `Kind` sets the usual power limits of that kind.
   * **Placing in the Inspector** (engines and sensors):
     * `Put on Surface` (sensors and thrusters) moves it to the outside of its part, along the line it points.
     * **Seen from the robot**: `Point Along`: `Forward`, `Left`, `Up`, `Back`, `Right`, `Down` and `Turn Around`. `Turn` (left) and `Tilt` (up) give any other angle in degrees. All of them are the robot's directions: +X is forward, +Y left, +Z up. A sensor stays level.
     * **Seen from the part** (closed at first): `Axis` or `Rotation (deg)`, the exact values in the frame of the part.
     * `Try It` moves a hinge or piston in the 3D view only. It goes back after any edit or when something else is selected.
     * **Warnings**, also in the Hierarchy and on the icon: a sensor that looks into the robot, and a thruster or sensor further from its part than a quarter of the robot.
   * **Inspector:** with several selected, how many of each kind, and `Duplicate`, `Group in Container` and `Delete`. Otherwise context cards for the selection: Sensor (with `GeomGroup Mask`), Engine, Robot, Part, 3D Object, `Terrain Brush`, `Environment Fields` or Transform.
   * **Shaping the terrain:** `Terrain` in the toolbar, `B`, or a brush in the Inspector while `Terrain` is selected.
     * **Brushes:** `Raise` (Shift lowers), `Smooth`, `Flatten` (to where the stroke starts, or an exact height), `Roughen`, `Ramp` (drag from start to end) and `Stamp` (`Hill`, `Rock`, `Step`, `Ditch`, `Crater` in exact sizes; Shift turns it upside down). `Size`, `Strength` and `Soft Edge` belong to all that need them. `[` and `]` change the size.
     * A ring on the ground shows size and soft edge, and the text at the mouse the height and slope there. The grid is finer while a brush is picked.
     * One stroke is one step for Undo. What stands on the ground moves along with it; what floats stays. The robot and loose objects rest on the highest ground below them, fixed objects follow the ground below their middle.
     * A click on the picked brush, `W`, `E`, `R`, or selecting anything else puts it away.
     * **Ready-made terrains:** `Flat`, `Meadow`, `Desert`, `Rocky`, `Mountains` and `Moon`, each with its own ground colors. A double-click in the `Terrains` folder of the Content Browser, or a button in the Inspector, replaces the whole ground as one step for Undo. The map keeps its size. Starts, goals and wide objects such as walls get level ground, and everything keeps its height above it. They cannot be dragged into the scene.
     * **Map:** length, width and `Detail` (the distance between two points) change together with `Apply Size`. At most 1024 points along a side; above 512 a line warns that it needs more memory. Another line suggests a detail that fits the robot.
     * Not possible, because the ground is a grid of heights: caves, overhangs and exactly vertical walls. Use 3D objects for those.
   * **Building a robot** (app rules; the design files show the result, not every rule):
     * `Robot` is an item added from the Content Browser. A scene holds at most one; its tile is greyed out while one exists. Projects without a starter begin without it.
     * Imported models and built-in shapes are always plain 3D objects. Dragging one under `Robot` in the Hierarchy makes it a part with an editable starting mass; dragging it out makes it a plain object again. If it carries engines or sensors, the app asks before removing them.
     * Importing only puts the model in `Content/Imported`. The user then drags it into the 3D view or onto `Robot`, and the units dialog opens at that point.
     * The robot and its first object are always in the same place. Something dropped on `Robot` from the Content Browser lands at the robot's position, and the first one stands where the robot was. When the first object is already in the scene, the robot moves to it instead, so a layout built in the scene stays intact.
     * Selecting `Robot` or a `Container` outlines everything in it.
     * `Robot` can hold several objects directly. They are fixed together unless a hinge or piston moves them.
     * Engines and sensors go only on objects inside the robot. Otherwise their tiles are greyed out with a hint.
     * Deleting `Robot` deletes everything in it (undo restores it). Training starts the robot at the spawn point, wherever it was built. `Fixed in Place` bolts it down there.
     * A `Goal Zone` shows `Reached By` (`Robot` or `Objects`), `Max Speed`, `Max Tilt` (robot only) and `Stay For`, with a line that explains them; a `Spawn Point` shows `Fall Speed` and `Tilt Jitter` too, and says so when episodes pick one of several. All three kinds have a `Rotation (deg)` and turn with the Rotate tool. A turned `Spawn Point` turns the robot that starts there, with its start speed; while it is selected, a white arrow shows where the robot will look. An object with mass has a `Start Jitter`.
     * The Reward Tuner shows `Reach`, `Lift` and `Each Object` only while a goal is reached by objects, and `Pace Speed` only while `Pace` is not 0. The help always lists all of them.
   * **Preview, `Score` card:** the points of the current run, one row per reward setting that is not 0, and the time left. When the episode ends, a notice says how (`Chassis hit Tree_3`) and the score stays; the robot can still be driven, and `Reset` starts a new episode.
   * **Leaving the map in Preview:** when the user drives and the robot falls below the ground, or gets further away than half the longest side of the ground (at least 20 m) from the ground and everything placed, also upwards, it goes back to the start with its engines released, and a toast says so (`core/play_area.h`). In training, in the `Success Test` and when the brain drives, the same limit ends the episode as a crash (`Went Too Far Away`).
   * **Settings, `This Computer` card:** processor, free memory and free disk space. `Test Speed` runs the user's own robot for a few seconds and shows the speed at the chosen instances and the best number for this computer; `Use Best` applies it. Below are the notices of the training check, or a green one when nothing speaks against training. The same check is used wherever a training can start.
   * **Inspector tabs:** the first is named after the selection (`Chassis Details`, or `Environment Details` when nothing is selected), the second is always `Project Settings`. Long names are shortened to 26 characters, `Details` always stays. The header shows the project's name only on `Project Settings`.
   * **Touch Rules:** a table in the Reward Tuner with a row for each part and the columns `Ground` and `Objects`, and the same two choices in the details of a part. Our guesses are faint, the user's own choices bright. Each list starts with `Automatic: <guess>`; `Reset to Automatic` clears all. More than 8 parts scroll.
   * **Settings Help:** every setting in the `Project Settings` tab has a question mark. It opens one window with all settings, section by section, scrolled to that one. It shows the value now, the default and what higher and lower do. `Help > Settings Help` opens it at the top.
     * The texts are in `assets/help/settings.json` and are built into the program. Values and defaults come from the code (`SettingValuesOf`).
     * A new setting needs a text there with the same title as its label, and a line in `SettingValuesOf`. A test fails without them.
   * **Sensors Help and Engines Help:** the same window (`HelpWindow`) for every kind of sensor and engine. In the details of one, every option has a question mark; the one of `Kind` opens the page at the top, where it says what the kind does, what the brain sends it and gets from it, when to use it, what it cannot do and what real ones are like. A list above the search shows the other kinds: only sensors for a sensor, only engines for an engine, never both. `Help > Sensors Help` and `Help > Engines Help` open it at what is selected if it is one, or at the last page. `now` only shows while something of that kind is selected.
     * The texts are in `assets/help/sensors/` and `assets/help/engines/`, one file for each kind. An option that is only a name there takes its text from `shared.json`. A test fails when a kind, or an option in the Inspector, is not explained. What only the NN Blueprint shows, such as `Fixed Power`, has its own section. `core/help.h` reads the texts, also for the AI tool `help.read`. No brand names; those are in `docs/SENSORS.md`.
   * **Precision Rigging Extensions** (not drawn in the design files): Triangle surface/edge/vertex snapping, Planar/Radial **Mirror Symmetry** (`Wing_L` $\leftrightarrow$ `Wing_R`), and toggleable CoM / Thrust Line-of-Action / Aero Lift HUD overlays.
   * **Component Focus Mode** (planned for later, not started, not drawn in the design files): open one component in its own viewport, like UE4's separate asset editors, so engines, sensors and other attachments can be placed more reliably.
     * The focused viewport shows only that component and what is attached to it, without the terrain or the rest of the scene.
     * Edits apply to the same component in the scene; it is not a copy.
     * To decide: how it opens and closes (double-click, right-click `Focus`, or a tab beside `3D Viewport`), whether it covers every component or only robot parts, and whether child parts are shown. The rule that engines and sensors go only on objects inside the robot still applies. `F` already means "move the camera to the selection", so this needs another shortcut or name.
4. **NN Blueprint tab (`#view-blueprint`) & Node Code Editor (`#code-modal`):** `+ Add Node`, `Auto-Layout`, `Validate Graph`, `Compile to PyTorch`, a shape-error chip, zoom controls (`- / 100% / + / Fit`), `24px`/`120px` dual grid, trainable/frozen Group Boxes (`Navigation Core [TRAINABLE]`, `Wing Stabilizer [FROZEN]`), category-colored nodes, red shape-mismatch wires, and a one-way Python editor with inline error-line highlighting.
   * **Built so far:** everything except group boxes and custom code nodes.
   * **`Compile to PyTorch`** writes the network's code and tries it in the chosen Python: it decides, learns, is saved and loaded. The window shows the result, inputs, outputs, weights, time per decision and the code, with `Copy Code`. With problems in the graph it goes to the first one instead. Without a ready Python it shows the list to choose from.
   * **Adding nodes:** `+ Add Node` or a right-click on the canvas opens a searchable list. Enter adds the highlighted node, and the new node is selected.
   * **Wires** are dragged from pin to pin, in either direction. A wire that is not allowed turns red and a tooltip says why. Dropping a wire on empty space opens the list and connects the picked node.
   * **Everything at once:** the dot at the right end of the `State & Sensors` header is one output with every chosen signal. Signals chosen later join its wires by themselves. Connecting it replaces single signal wires into the same input.
   * Clicking `Engine Outputs` lists the engines with a checkbox each. An unticked engine leaves the node and gets a fixed value instead (`Fixed Power` or `Stays At`). Mirrored engines are chosen separately. An engine that follows another one is listed without a checkbox.
   * Node sizes such as `Outputs` are fields without a slider. Dropout's `Probability`, `Fixed Power` and a hinge's `Stays At` also have one.
   * **Problems:** the node gets a red border and a `!` mark, wires into it turn red, and the Inspector explains it. The bar shows how many there are. Clicking that count or `Validate Graph` goes to the first one.
   * **Auto-Layout** lines the nodes up in columns along the wires; nodes without wires go in a row below.
   * Every change is one undo step.
   * The Hierarchy and Inspector stay visible in both tabs; the Content Browser is only under the 3D Viewport, the AI chat under both.
   * Delete and the Inspector follow whatever was clicked last, a node or something in the scene, and only that is highlighted. Leaving the tab ends the node selection.
   * Clicking `State & Sensors` lists everything the robot offers in the Inspector, grouped by source, with a checkbox each.
   * Right-drag pans, scroll zooms (50–180%), left-drag on empty space selects several nodes. Dragged nodes snap in 16 px steps; hold Alt to move freely.
   * Text looks slightly soft above 100% until Dear ImGui is updated to 1.92.
   * **Reopening a project** brings back its camera, selection, collapsed and locked Hierarchy rows, open tabs and whether the icons of engines and sensors show. They are kept per project on this computer (`recent_projects.json`), not in the project, so they never count as a change. It always opens in Edit Mode.
5. **Preview Mode (`#screen-preview`):** One copy of the scene runs with MuJoCo in real time, starting at the spawn point. The project is not changed.
   * **Top right:** `Pause` / `Play` (`P`), `Reset`, speed (`0.1x` to `1x`), `Follow` (the view moves with the robot, and objects between it and the camera become see-through), `Rays` (sensor rays in the 3D view) and `Forces` (lift, drag and wind). A computer that cannot keep up shows slow motion.
   * The Hierarchy only selects. Undo, delete, rename and drag wait until Edit Mode, and the camera returns to where it was there.
   * **`Who Drives`:** `Me` or `Brain`. With `Brain`, a list offers every saved brain of the project with its score, `Best` first. The driver can change at any moment; the robot goes on from where it is.
     * The brain only does what it learned, without the random tries of training. The motor sliders then show what it does and cannot be dragged.
     * Time waits while the brain wakes up. When its episode ends, the next one starts after a moment from another place around the spawn point. `Reset` goes back to the middle.
     * A notice says why when there is no brain, no Python, or the brain does not fit the robot any more (the same check as `Go On`). When it stops by itself, the user is driving again and gets `Try Again`.
     * An error about the brain can be clicked anywhere and opens `Connect Brain`. While the brain drives, `Connect...` does the same.
   * **`Success Test`:** 100 episodes from different starts, always the same ones, so brains can be compared. It runs in the background and shows how often the goal was reached and how the other episodes ended. A changed scene or another brain clears the result.
   * **Live panel:** `Motors` has one slider per engine. Hinges and pistons with limits go to a position; wheels and thrusters get a share of their force; `Release All` sets them back. `Sensors` lists the nearest distance of each sensor, and for an `Accelerometer` how strongly it is pushed. Below is the selected engine, sensor or part (otherwise the whole robot) with a plot of the last 5 s, a polar scope for `RayFan` and `DopplerRadar`, and a picture for `DepthGrid`. An engine that follows another one has a greyed-out slider.
   * A thruster shows an arrow for its push, 1 m long at full power, and blows a stream of pale air out of its nozzle, the other way (`particles::BlownAir()`): longer and brighter with more power, in gusts that move with the simulated time, so `Pause` stops them. With the robot itself in the way, as behind the plane's propeller, it is wide enough to flow around it. Only a picture; it pushes nothing. Train Mode does not show it, because recordings hold no engine power. A yellow cross marks where a ray hit.
   * **Problems:** a part without weight stops the preview and says so, with `Show in Edit Mode`. An engine with nothing to move and extreme weight differences are only warnings. When the physics becomes unstable, it pauses at the start and says why.
   * **Wind and lift:** `Forces` shows them as arrows on every part: amber for lift, red while the wing stalls, teal for drag. 1 m is the weight of the whole robot. A pale blue arrow above the robot shows the wind, 1 m at 5 m/s.
     * The `Air` card below the body lists wind, lift and drag, for a single wing also its airspeed and angle of attack, and names the wings that stall.
     * `Generates Lift` starts with the area and directions of the part's shape. A part that is no wing has `Air Drag` instead (1 = as its shape, less = streamlined).
6. **Train Mode (`#screen-train`):**
   * **Before the first training:** one column with `Start Training`: the instances, the Python and every warning or error, and the Python list when none is ready.
   * **Middle, once it trains:** 1, 2, 4 or 8 robots side by side (`Robots on Screen`), in even rows that fill the space. The number is remembered. Each view shows:
     * its name (`Robot 3`), a button that opens a searchable list of all IDs, `Best Lately` and `Worst Lately` (of the last 100 episodes of all robots);
     * how the episode ended and its score, its number, and a playback line that can be dragged;
     * with wind in the settings, a pill below its name: `Wind`, all of it at the robot at that moment of the recording, and with `Gusts` also `Gust`, how much the gust adds to it (`+`) or takes from it (`-`). Recordings from before this was kept show neither.
   * A training runs hundreds of times faster than real time, so a view plays a finished episode and then the newest one of that robot. `Hold` and `0.5x` to `4x` change only the pictures, never the training.
   * Double-click a view to see only it; `Show All` or another double-click goes back. All views share one camera; `Follow` keeps it on each robot. Objects between the camera and the robot become see-through.
   * The views show the scene as it was when the training started, also when the project has changed since. They stay after the training ended.
   * **Indicator in the top bar (`TrainPanel::Indicator`)**, left of the readout, in Edit, Preview and Train: `Training`, `Training Paused`, `Training Failed` or `Training Finished`. It is only about the open project; other projects never show there.
     * Hovering shows a card with the main numbers, the score curve, `Pause` / `Resume` and `Stop`. A click opens Train Mode.
     * There is none without a training or after `Stop`. One that ended by itself stays until Train Mode was open. In a narrow window it takes the place of the readout.
   * **Right panel:** time, episodes, average score, goals, best saved score, last checkpoint and speed, with `Pause` / `Resume` and `Stop`, which saves first. Below are the curves `Average Score`, `Reached the Goal`, `Trying Things Out` (exploration) and `Value Loss`, from the first episode until now. Afterwards: `Go On` from the last checkpoint, or `Start From Scratch`, which keeps earlier checkpoints.
   * **When the project changed since the last training**, the changes are listed by `Robot`, `Rewards`, `Scene` and `Learning`, the first two as warnings. The choices are then `Go On With Changes`, `Go On As Before` (the training's own copy; the open project stays as it is) and `Start From Scratch`. When the network changed, a warning names what does not fit, and `Go On With Changes` is missing.
   * While paused or ended, a chip in the bar says that the views show the last recordings.
   * **Project Hub:** `Trainings in the Background` lists what trains while no project is open, with `Watch` (opens the project in Train Mode), `Pause` and `Stop`. Trainings that ended by themselves stay listed for a day.
7. **Add 3D Model dialog (`#import-modal`):** Opens when an imported model is put in the scene. Shows the file, its contents and its size, and asks for the model's units and whether to keep its pieces separate. Collision boxes are fitted automatically. `+ Import...` itself opens the system file picker and has no dialog.
   * Warnings from `ai/SAFETY.md` show here with the actual number and what to do: a large file, many triangles, many separate pieces (with `Join Into One`), an unlikely size, a picture that is shown smaller. They never stop the user. What is above the hard limits is already refused at `+ Import...`.
   * **Low disk space:** importing, saving and exporting say how much is free when it is below 2 GB, and stop before writing when it is not enough.
8. **Package, Export & Reuse dialog (`#export-modal`):** Project folder tree, `Studio Package` (`.brn`), `Native MuJoCo` (`.mjz`) and `Standalone Brain` export, and `Import Environment` / `Import Robot Rig` from another project.
9. **Export Brain dialog (`#brain-modal`):** Opens from the export dialog and from `File`. A list to choose the brain, and one line that says what happens when a sensor fails, such as `If a sensor fails: all engines off`. `Change` opens `Safe Power` below it, with one slider per engine that the network controls, 0 % at first, saved in the project.
   * A brain that does not fit the robot says why and cannot be exported. Without a Python, the usual list to choose one appears.
   * That notice opens `Connect Brain` too. A connected brain is exported with its connections.
   * A warning always reminds of low power and an emergency stop.
   * The result names the folder and says separately whether `PyTorch` and `ONNX` were checked. Never call a file checked that nothing has run. Changing the robot or the brain clears the result.
10. **Connect Brain dialog (`#connect-modal`):** Which engine and signal of this robot takes the place of each one that the brain learned with. The brain's list is fixed on the left, the user chooses on the right.
   * Boron fills in what is clear: the same thing, then the same name, then the only one that fits. Signals follow the engine they came from. `Match Again` goes back to that.
   * `OK`, `Check This` (Boron chose it), `Different` (works, but not like in training), `Not Connected` or `Cannot Connect`. Only the last two show their reason below the list; the others show it on hovering over the status, which then has a question mark.
   * Block only what cannot run: nothing chosen, another number of values, a signal that is not there, one engine for two outputs. Another kind of engine or sensor is `Different`: the engineer may choose it, Boron never suggests it.
   * Small differences do not make a row `Different`: a place that moved by at most 10 % of the longest side of the robot, and how often a sensor measures. They are only in the tooltip.
   * `Connect` needs every row filled and none blocked.
   * Below the rows is the summary, and what is different about the whole robot: its weight, the decisions per second, engines that the brain does not know.
11. **AI Chat (`#ai-chat`):** Help about what is open, on every screen of a project. Not on the Project Hub.
   * **Closed**, it is one line below the view, such as `Ask AI about this network`. A click on it, `Ask AI` in the top bar or `Cmd/Ctrl+L` opens it, ready to type. A text that was not sent yet stays, also in that line.
   * **`Bottom`** is below the view, as a tab beside the Content Browser in the 3D Viewport. **`Side`** is a column at the right edge, as wide as half the window at most; in a small window it covers the Inspector. **`Full`** covers the screen and its side panels; going to another screen ends it. `Hide` closes it.
   * Moving it keeps the conversation. The place and size are remembered, but a project never opens with `Full`.
   * Text is at most `tokens::ReadingWidth` wide. After a question, the view goes to that question, so the answer reads from its start.
   * `AI sees` shows what goes along with a question: the screen, what is selected, the state and score of a training. The hint and the three ideas to start with depend on the screen.
   * Everything it changed is one row. One button is for all rows of an answer, on the last one: `Undo`, or `Undo All` when there are several. It is off once something else has changed, so it never takes back the user's own work; `Cmd/Ctrl+Z` still goes back step by step. During a training it only suggests, with `Apply`.
   * A text that starts with `/` runs a tool, without an AI: `/scene.add kind=piston on=Body`. `/help` lists all of them, `/help scene.add` tells more about one.
   * `Stop` takes the place of `Send` while it thinks. `New Chat` starts over. A small button copies a message (`ui::CopyButton`): beside a question, below an answer, whose changes are copied too. It turns green for a moment. There is no right-click menu.
   * The chip on the right names the model that answers. A click on it opens `Connect AI`.
   * **Without an AI** the empty chat has a `Connect AI` button. Sending a question opens the window and keeps the text. Texts that start with `/` work.
   * **`Connect AI`** lists Claude, ChatGPT, Gemini, Grok and DeepSeek, each with its own key. The chosen one is asked from then on. Without a key it has a field for one, `Connect` and `Get a Key...`, which opens the page of the company. `Connect` asks for the list of models, which also checks the key. With a key it has the model and `Disconnect`, which removes the key.
   * The window says that a key is paid by use, where questions go and where the key is kept. The empty chat names the company as well.
   * **`Connect Apps`**, beside `Connect AI` in the empty chat and in the bar once there are messages, lets an app such as Antigravity or Claude work on the open project with its own subscription. The window has the switch `Let other apps control Boron` (off at first, remembered), who is connected, and one setup for every app that supports MCP: the settings text to copy, and the plain path for apps that ask for a command.
   * While an app is connected, a green chip with its name takes the place of the button in the bar. A click on it opens the window. Both are left out when the bar is too narrow; `View > Connect Apps...` always opens it.
   * What an app changes appears in the chat below `From Antigravity`, as rows with `Undo` like any other. What it only reads is not shown.
   * While it works, the chat says at what: `Reading the scene...`, `Changing settings...`. The answer appears when it is complete. A problem is said in the chat, with what to do about it.
   * Keys typed there never act on the scene.

### Known differences between the design files and the rest of the plan
These are not decided. Keep the plan as written until they are.
* **Preview Mode:** the app has no `Blueprint Preview` strip yet. It adds speed pills, `Follow`, `Rays`, motor sliders and a list of sensor values, which the design does not show.
* **Ahead of the app:** the design also shows group boxes and custom code nodes, which are planned.
* **Model files:** the app imports `.glb`, `.gltf`, `.obj` and `.stl`. The viewport shows the base colors and textures a model comes with; there are no controls to edit them. A missing texture or `.mtl` file is a warning in the dialog, not an error. `.stl` files store no units, so the dialog starts at millimetres and asks the user to check the size. They come in without colors, with +Z up; each solid of a text `.stl` is a separate piece, and a binary `.stl` is always one piece.
* **Terrain size:** the design shows a `256×256` heightfield; new projects use `128×128`, and up to `255×255` with a ready-made terrain.

### B. Physical Feature Pin Catalog (Left Side of Blueprint)
The Blueprint shows only the robot's data (parts, engines, sensors) plus goal direction and distance measured from the robot. Users choose which features go into training. Deleting the robot removes its inputs and outputs but keeps the network layers.

Dragging a part or sensor onto the Blueprint canvas exposes body-frame physical pins:
* **Kinematics & IMU:** `Local Linear Vel [3]`, `Angular Vel (Gyro) [3]`, `Local Accel (IMU) [3]`, `Gravity Dir (Local) [3]`, `Altitude [2]`.
* **Aerodynamics:** `Local Airflow [3]`, `Angle of Attack (α) [1]`, `Sideslip (β) [1]`, `Dynamic Pressure (q) [1]`.
* **Joints, Actuators & Contacts:** `Joint Pos [1]`, `Joint Vel [1]`, `Actuator Current Force [1]`, `In Contact [1]`, `Contact Normal Force [1]`.
* **Navigation & Sensors:** `Goal Dir (Local) [3]`, `Goal Dist [1]`, `RayFan [nray]`, `Sonar [1]`, `Doppler Radar [nray, 2]`, `Altimeter [1]`, `Depth Grid [rows, columns]`, `Object Tracker [4]`, `Accelerometer [3]`.
* **Built-In Robotics Layers:** `RunningNorm` (online observation normalizer), `HistoryStack(k)` (frame-stack memory), `Linear`, `LayerNorm`, `Dropout`, `GRU/LSTM`, `Tanh`, `SiLU`, `ReLU`, `GELU`, `Sigmoid`, `Concat`, `Split`, `Add`, `Multiply`, and `Custom` one-way Python modules.
