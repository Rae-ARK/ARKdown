# UI design

Two stylesheets, chosen at runtime by `main.js` based on
`get_platform_info` (`src-tauri/src/commands.rs`): `styles/material.css`
on Android/iOS, `styles/tenfoot.css` everywhere else. `styles/theme.css`
holds the token layer both build on, so neither stylesheet hardcodes a
color or spacing value directly — see that file for the full list.

## Mobile: Material Design 2, not MD3

Deliberately the older spec, not Material You/MD3:

- MD2's elevation scale is a fixed set of box-shadow values keyed to a
  dp number (`--md-elevation-2`, `--md-elevation-4` in `material.css`).
  It renders identically in a plain WebView on every Android version
  this app targets. MD3's dynamic color extraction from the system
  wallpaper has no equivalent API surface to source from inside a
  WebView without a dedicated plugin bridge.
- MD2's type scale (34/24/20/16sp headings, 16sp body — see the
  `.doc-container h1`–`h6` rules in `material.css`) is static and
  documented once; nothing here needs to react to a user's Material You
  theme at runtime for a text-reading app.
- 56dp app bar height and 48dp minimum touch target are both MD2 spec
  numbers, encoded as CSS custom properties (`--md-appbar-height`,
  `--md-touch-target`) rather than magic numbers, specifically so a
  later contributor can grep for the spec name instead of guessing why
  `56px` appears where it does.

## Desktop: "ten-foot" UI, in the living-room-app sense

Not "the mobile UI but bigger" — three specific, separately justified
choices, documented inline in `tenfoot.css`:

1. A capped content column (`--tenfoot-content-max-width: 920px`).
   Scaling type up without capping line length just produces a very
   large unreadable line; readability at distance is about character
   count per line, not font size alone.
2. Focus state as the primary input signal, not hover. A sofa-distance
   desktop session is as likely to be keyboard/remote-driven as
   mouse-driven, so `:focus-visible` gets a 4px outline *and* a slight
   scale transform (`--tenfoot-focus-scale`) — redundant on purpose,
   since outline alone can wash out against a bright image background.
3. Larger vertical rhythm (`--ark-space-5` used more liberally) than the
   mobile stylesheet, because a keyboard/d-pad scrolls in bigger jumps
   than a mouse wheel.

## Where this breaks down (known gap — see `proposal/`)

Neither stylesheet currently handles a desktop window resized down to
phone width, or a tablet in between the two "modes." `get_platform_info`
only reports OS, not viewport size. Fine for v0.1; worth a proper
container-query-driven breakpoint once real usage surfaces whether it
actually matters.
