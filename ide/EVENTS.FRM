; SpIDE form
form events "Events" dialog 616 280
label l1 16 16 136 16 "Events of:"
combo item 160 16 440 16 "" change=ev_item
label l3 16 40 136 16 "Its routine in:"
combo lang 160 40 280 16 "As it is; a new one: ask me\nC\nAssembler\nBASIC"
list list 16 72 584 144 "" change=ev_pick
label l2 16 224 584 16 "Click an event: its routine opens. There Shift-Help shows what it can do."
button cancel 264 252 88 16 "Cancel" cancel
