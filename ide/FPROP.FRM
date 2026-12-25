form fprop "Form properties" dialog 544 344
label l1 16 12 56 16 "Name:"
edit name 80 12 64 16 "" max=8
label l2 16 32 56 16 "Title:"
edit title 80 32 312 16 "" max=39
label l3 16 56 56 16 "Width:"
edit w 80 56 32 16 "" max=4
label l4 128 56 64 16 "Height:"
edit h 192 56 32 16 "" max=4
label l9 240 56 56 16 "Files:"
edit files 296 56 96 16 "" max=12
label m1 408 56 48 16 "Fill:"
edit fill 456 56 40 16 "" max=5
label m2 168 12 64 16 "Palette:"
edit palette 240 12 96 16 "" max=12
radio window 16 80 80 16 "Window"
radio dialog 112 80 80 16 "Dialog"
radio document 208 80 88 16 "Document"
radio desktop 304 80 104 16 "Background"
check block 16 100 80 16 "Modal"
check remember 104 100 176 16 "Remember its place"
check contents 288 100 176 16 "Keep its contents"
check tool 432 80 96 16 "Tool"
box ev 16 128 344 176 "Routines"
box fr 376 128 152 176 "Window"
check title_ 392 144 120 16 "Title bar"
check closer 392 164 120 16 "Close box"
check fuller 392 184 120 16 "Full box"
check sizable 392 204 128 16 "Can be sized"
check icon 392 224 120 16 "Icon box"
check right 392 244 120 16 "Scrolls down"
check bottom 392 264 128 16 "Scrolls across"
label l5 24 140 64 16 "Open:"
edit open 96 140 248 16 "" max=31
label l6 24 160 64 16 "Close:"
edit close 96 160 248 16 "" max=31
label l7 24 180 64 16 "Key:"
edit key 96 180 248 16 "" max=31
label l8 24 200 64 16 "Done:"
edit done 96 200 248 16 "" max=31
label la 24 220 64 16 "Draw:"
edit draw 96 220 248 16 "" max=31
label lb 24 240 64 16 "Click:"
edit click 96 240 248 16 "" max=31
label lc 24 260 64 16 "Load:"
edit load 96 260 248 16 "" max=31
label ld 24 280 64 16 "Save:"
edit save 96 280 248 16 "" max=31
button ok 80 316 80 16 "OK" default close
button cancel 184 316 80 16 "Cancel" cancel
button events 288 316 112 16 "Events..." close
