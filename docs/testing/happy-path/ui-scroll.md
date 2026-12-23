# ui scroll

A scroll goes to what is under the pointer, so each injected one follows a move: `ev=move,x,y&ev=scroll,x,y,-1`.

1. `--scene=ui_scroll`: four captioned frames; lint count 0.
2. Scroll -1 over the forty rows: the list moves up a notch, its tree node's `scroll.y` 48, and the row now under the pointer is lit.
3. Scroll -1 over the numbered row at the right: nothing moves.
4. With Shift, `ev=move,x,y&ev=keydown,shift&ev=scroll,x,y,-1&ev=keyup,shift`: the numbered row moves left a notch, `scroll.x` 48; with a delta of 1, back to 0.
5. By hand, Shift and a real wheel over it: the same.
