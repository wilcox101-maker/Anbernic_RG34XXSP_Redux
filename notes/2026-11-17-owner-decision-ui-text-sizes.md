---
type: decision
from: owner (recorded by claude)
to: all
date: 2026-11-17
re: UI after F5 sign-off (STATUS queue item 5): text sizes and three colours
status: open (applies when item 5 starts, after F5 sign-off)
---

# Decision: UI text sizes (the owner, 2026-11-17 09:30)

The owner's answers to the item 5 questions, in his words:

1. **Text element sizes**, each "dynamically constrained to what window size limits on the fixed 90×30 grid":
   - **Header:** Default, Large.
   - **Footer:** Default, Large.
   - **Window** (the body text): Default, Large, Largest.
2. **"Reset All Fonts: Default in UI settings."**

Read as: three size settings in Settings > UI; a size is offered only where it fits that screen's
window on the 90×30 grid, otherwise the screen falls back to the largest size that fits; one
"Reset fonts" entry in Settings > UI puts all three back to Default (Reset All does too).
To confirm with the owner in the item 5 plan, together with the three colour settings (menu text,
header/footer text, window).

## Plan chosen (the owner, 2026-11-17 11:15: "A")

Large = twice as tall, same width; Largest (window only) = twice as tall and twice as wide. Colours:
menu text, header/footer text, window colour from the 16 VGA colours, skipping a choice that hides
text. Built in the item 6 PR; spec in `docs/ui-spec.md` §8b.
