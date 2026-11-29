# Design Rules

> Source: [Cutefish — Design Rules](https://cutefish.org/docs/design-rules/)

Layout rules for every surface: shell, Settings, applications and toolkit controls.
Sizes are in **logical pixels** unless stated as **device pixels**.

---

## Quick Reference (Design Tokens)

| Token | Value | Usage |
|---|---|---|
| `smallRadius` | 8 | Fields, combo boxes |
| `mediumRadius` | 10 | Buttons, sidebar selections |
| `bigRadius` | 12 | Cards |
| `windowRadius` | 14 | Windows, menus |
| Panel radius (Wi-Fi, Sound, Battery) | 16 | Quick-settings panels |
| Card padding (horizontal / vertical) | 16 / 12 | Card content |
| Card spacing | 12 | Gap between cards |
| Section label / footnote gap | 8 | Distance from its card |
| Row height | 44 | Default row |
| Row height (slider / tall control) | 52 | Rows with controls taller than a switch |
| Row height (two lines) | 56 | Rows with secondary text |
| Dialog content margin | 16 | From dialog edges |
| Dialog block spacing | 16 | Between blocks |
| Dialog footer button spacing | 8 | Between footer buttons |
| Dialog title size | 12 px | Centered title |
| Menu row height | 26 | Menu items |
| Menu separator height | 12 | Menu separators |
| Menu margin | 5 | Every side |
| Menu text start | 17 | Leading text offset |
| Menu min width | 168 | Minimum menu width |
| Popup offset | 6 | From the source bar and screen edge |
| Tab title padding (short / long) | 12 / 28 | From tab sides |

---

## 1. Restraint

- Each page is **one clear thing** with **one hierarchy**.
- Use **one accent** only.
- Add no decoration of your own: **no glows, badges, illustrations or effects** that the toolkit's controls do not already draw.

## 2. Pixel Grid

At fractional scales an odd logical coordinate falls between device pixels. **Every edge must land on a whole device pixel.**

- Draw through `Painter`, which rounds each edge to the device grid at its absolute position, so boxes sharing a logical edge share a device edge. Rounded shapes and icons snap their first edge and keep their size.
- Borders, separators, insets and hairlines are **whole device pixels, at least one**. Use `drawRoundedRect`, `strokeRoundedRect`, `drawHorizontalLine`, `drawVerticalLine`, and `ui::Icon` for icons — never an antialiased rect at a fractional position.
- Text sits on whole device pixels **vertically**.
- Center content by **rounding each half on its own**, so the two sides differ by at most one device pixel.

> Layout tests verify these rules at scales **1**, **1.75** and **2**.

## 3. Color

- Colors come from the theme's **`ColorId` roles**, which define the light and dark value of each role once. **Do not pick RGB values in a view.**
- The accent is **`Highlight`** — the color the user chose in Settings.
- Destructive actions use the **theme's red**.

### Hairlines

- **Row separator:** one device pixel of `ColorId::Separator`, inset at both ends by the card's horizontal padding.
- **Header / sidebar edge:** `ColorId::HeaderSeparator`, half a logical pixel thick — one device pixel with its alpha scaled down below 2x.

## 4. Corners

| Radius | Value | Applies to |
|---|---|---|
| `smallRadius` | 8 | Fields, combo boxes |
| `mediumRadius` | 10 | Buttons, sidebar selections |
| `bigRadius` | 12 | Cards |
| `windowRadius` | 14 | Windows, menus |

- **Continuous corners** suit large cards and panels, where the radius is small relative to their size.
- A **pill** or a control whose radius is close to half its height keeps a **circular curve** — a continuous curve would flatten it into a lumpy square.

## 5. Insets in a Rounded Container

An element inset into a rounded window, panel or card (hover/selection background, tile, footer row):

- Keeps the **same gap** to every container edge it touches.
- Uses radius **`container radius − gap`**, so its corners stay concentric with the container's.
  - Continuous corners are subtracted the same way; a `RoundedShape` with an inset draws the parallel curve.
  - If the result is **≤ 0**, use the control's own radius.
- The **background** grows to meet the gap; **text and icons** stay at the container's content padding.

**Examples**

| Container | Container radius | Gap | Inner radius | Text inset |
|---|---|---|---|---|
| Wi-Fi / Sound / Battery panel | 16 | 6 | 10 | 16 |
| Menu | 14 | 5 | 9 | 17 |

## 6. Cards and Rows

- **Card:** radius 12, horizontal padding 16, vertical padding 12. Cards stand **12** apart.
- **Section label / footnote:** sits **8** from its card and shares the card's horizontal padding, so every text edge on a page lines up.
- **Row height:**
  - **44** — default
  - **52** — holds a slider or a control taller than a switch
  - **56** — has a second line of text

## 7. Dialogs

- A titled dialog is a **`ui::DialogWindow`**. Its title is **12 px**, centered on the window and on the window controls' line. **Do not build a header by hand.**
- A **sub-page** (e.g. IP settings of a network) replaces the content in the same window and shows the back button. It **never opens a second window**.
- Content keeps **16** from the dialog's edges; blocks stand **16** apart.
- **Footer buttons** stand **8** apart. Primary button at the **end**; destructive or extra button at the **start**.
- An alert without a title bar is a **`ui::ConfirmDialog`**: Cancel at the start, confirming button at the end; the confirming button goes **on top** when they stack.

## 8. Menus and Popups

- All menus share one set of metrics — **do not change them per menu**:
  - Rows **26**
  - Separators **12**
  - Margin **5** on every side
  - Text starts at **17**
  - Minimum width **168**
- A menu button on the right of a title bar opens its menu **directly under the button**, its leading edge on the button's plate (`Menu::popupFor`). Other menus open **at the pointer**.
- Menus, panels and tooltips keep **6** from the bar they open from and from the screen edge.

## 9. Scroll Bars

A scroll bar **never runs into a rounded corner**. Its ends stop `ScrollBar::cornerPadding(radius)` in, keeping the handle's end concentric with the corner and one inset clear of it. **Never pick the padding by hand.**

- Scroll view filling a rounded card or plate → `ScrollView::setCornerRadius(radius)` (also clips content).
- Scroll view whose bottom edge is the window's or panel's → `ScrollView::setBottomCornerRadius(radius)` (pads bottom ends only).
- Bar placed by hand → `ScrollBar::setPadding` with `cornerPadding`, minus any margin it already keeps above the edge.

**Placement**

- A page's scroll bar sits against the **window's right edge**; a dialog's against the **dialog's** edge. The scroll view spans the full width, and page margins become insets of its content.
- A list in a **side column** keeps its bar at the column's trailing edge. That edge meets the next column, not a window corner, so the bar keeps the default `ScrollBar::inset` and does **not** call `setBottomCornerRadius`.
- Under a header, tab bar or other strip that content scrolls beneath, the track starts one inset below it:
  `setVerticalBarPadding(header + ScrollBar::inset, ...)`. A bottom strip works the same way.

## 10. Tab Bars

- When tabs overflow, **both ends stay round pills**; tabs scrolling past are clipped by the pill's curve, never cut flat.
- **No edge fade.**
- Wheel scrolling moves freely **without snapping** to tab edges.
- Title padding: short title keeps **12** from the tab's sides, long title **28**.
- Hovering **never changes** how a title is elided.
