form prop "Properties" dialog 480 336
label l1 16 16 56 16 "Name:"
edit name 80 16 248 16 "" max=31
label l2 16 40 56 16 "Text:"
edit text 80 40 384 16 "" max=78
label l3 16 72 24 16 "X:"
edit x 40 72 32 16 "" max=4
label l4 88 72 24 16 "Y:"
edit y 112 72 32 16 "" max=4
label l5 160 72 56 16 "Width:"
edit w 216 72 32 16 "" max=4
label l6 264 72 64 16 "Height:"
edit h 328 72 32 16 "" max=4
label l7 376 72 48 16 "Max.:"
edit max 432 72 24 16 "" max=2
label l11 320 256 40 16 "Page:"
edit page 368 256 16 16 "" max=2
label l14 392 256 32 16 "Tag:"
edit tag 424 256 40 16 "" max=5
box an 16 208 288 80 "Anchors: click a side"
canvas anchor 32 220 96 60 "" draw=anchor_draw click=anchor_click
label a1 136 218 160 16 ""
check sharex 136 234 160 16 "Shares the width" click=anchor_share
label a2 136 252 160 16 ""
check sharey 136 268 160 16 "Shares the height" click=anchor_share
box ev 16 112 288 88 "Routines"
label l8 24 128 64 16 "Click:"
edit click 88 128 208 16 "" max=26
label l9 24 152 64 16 "Change:"
edit change 88 152 208 16 "" max=26
label l10 24 176 64 16 "Draw:"
edit draw 88 176 208 16 "" max=26
check def 320 112 152 16 "Default"
check can 320 136 152 16 "Cancel"
check clo 320 160 152 16 "Closes form"
check dis 320 184 152 16 "Disabled"
check hid 320 208 152 16 "Hidden"
check chk 320 232 152 16 "Checked"
check bar 320 280 152 16 "Window's bar"
check small 320 88 152 16 "Small pictures"
button ok 64 304 80 16 "OK" default close
button cancel 160 304 80 16 "Cancel" cancel
button events 256 304 128 16 "Events..." close
