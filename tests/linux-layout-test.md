# Linux proportional layout test

1. Open Diagnostics, select Proportional layout, and Paint Screen.
2. Select Application. Widen the window: A/B/C should occupy approximately 25/50/25 percent when minimum sizes permit. Centered stays centered; Left and Right stay at opposite edges.
3. Increase height: Top, Center, Bottom and Fill demonstrate vertical alignment in the first weighted row. The first weighted row receives twice the height of the second, subject to minimum heights.
4. Shrink the window: no wrapping or overlap; scrollbars appear when the minimum layout exceeds available space.
5. Test buttons and the SETBUTTON request; resize again.
6. Submit each invalid request individually: negative weight, NaN, HEIGHT with WEIGHT, and invalid VALIGN must each increment the error counter without adding controls.
7. Submit the long text request to test horizontal overflow; repaint to reset.
8. Repeat existing All controls and Console presentation tests, then repeat on Raspberry Pi.
