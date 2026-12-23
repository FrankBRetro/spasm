form prop "Properties" dialog 480 288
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
button ok 40 256 80 16 "OK" default close
button cancel 152 256 80 16 "Cancel" cancel
