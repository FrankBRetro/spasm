; SpIDE form
form actions "Insert action" dialog 616 320 key=act_key
canvas here 16 8 584 52 "" draw=act_here
label l1 16 64 48 16 "Find:"
edit text 64 64 152 16 "" max=24 change=act_find
list names 16 88 296 188 "" change=act_pick
label l2 328 64 40 16 "For:"
combo on 368 64 232 16 "" change=act_on
canvas view 328 88 272 188 "" draw=act_draw
button insert 152 292 96 16 "Insert" default close
button look 264 292 96 16 "Look up..." close
button cancel 376 292 80 16 "Close" cancel
