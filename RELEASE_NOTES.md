0.1.15-dips (a test build, not a release):

- Keypad 3, or a USB pad's Home button, opens the game's settings: shields, difficulty, bonus shields, demo sounds and coins, as the arcade's DIP switches. They're kept in `starwars.dip` next to the set, and in `starwars.nv` as the game keeps them. A change starts the game again with your high scores kept.

Changes since 0.1.11:

- Your MAME set can go anywhere on the card now. With cart firmware 1.11 or later, the cart looks for `/ARCADE/starwars.zip`, and if it isn't there it asks you to pick the set once and remembers where it is. With older firmware it looks only in `/ARCADE` and `/STARWARS`, and at `/STARWARS.ZIP`.
- High scores and settings are now saved as `starwars.nv` next to the set. While the set stays in `/STARWARS`, that's the same file as the old `/STARWARS/STARWARS.NV`. If you move the set, move that file with it as `starwars.nv`.
- More USB pads work: Xbox 360, Xbox One and Series pads, and the Logitech F310 in either mode. Pads that showed up but never sent their buttons work now too. The Xbox pad support is ported from OGX-Mini (MIT).
- Fixes the full-screen flashes and most of the stray lines on consoles without the Super Game Module.

Source: https://github.com/plasticbugs/parrot-plugin-starwars/tree/v0.1.14
