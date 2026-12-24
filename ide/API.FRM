; SpIDE form
form api "Look up" dialog 600 312 key=api_key
label l1 16 16 48 16 "Find:"
edit text 64 16 168 16 "" max=24 change=api_find
list names 16 40 216 224 "" change=api_pick
canvas view 248 16 336 248 "" draw=api_draw
button insert 144 280 96 16 "Insert" default close
button header 256 280 112 16 "Declaration" close
button cancel 384 280 80 16 "Close" cancel
