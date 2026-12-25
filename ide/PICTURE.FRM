; SpIDE form
form picture "Picture" window 448 344 remember close=pic_close key=pic_key front=pic_front done=pic_front
toolbar tools 16 8 68 84 "=PEN.IMG ~Pen?\n=LINE.IMG ~Line?\n=FRAME.IMG ~Box?\n=FILLED.IMG ~Filled box?\n=FILL.IMG ~Fill?\n=PICKUP.IMG ~Pick a colour up?" click=pic_tool
button undo 8 136 88 16 "Undo" click=pic_undo
toolbar change 8 164 88 24 "Change:Mirror;Upside down;Turn;To the left;To the right;Up;Down;Clear" click=pic_change
button size 8 200 88 16 "Size..." click=pic_size
canvas dots 104 8 260 260 "" draw=pic_draw click=pic_click
canvas colours 376 8 64 144 "" draw=pic_colours click=pic_colour
canvas real 376 164 64 104 "" draw=pic_real
label where 104 276 336 16 ""
button save 104 308 80 16 "Save" default click=pic_save
button saveas 200 308 104 16 "Save as..." click=pic_saveas
button close 320 308 80 16 "Close" click=pic_leave
