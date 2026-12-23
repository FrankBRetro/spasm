form fprop "Form properties" dialog 408 280
label l1 16 16 56 16 "Name:"
edit name 80 16 64 16 "" max=8
label l2 16 40 56 16 "Title:"
edit title 80 40 312 16 "" max=39
label l3 16 72 56 16 "Width:"
edit w 80 72 32 16 "" max=4
label l4 128 72 64 16 "Height:"
edit h 192 72 32 16 "" max=4
radio window 248 72 80 16 "Window"
radio dialog 328 72 80 16 "Dialog"
check block 80 96 312 16 "Modal: the program waits for it"
box ev 16 128 376 104 "Routines"
label l5 24 136 64 16 "Open:"
edit open 96 136 248 16 "" max=31
label l6 24 160 64 16 "Close:"
edit close 96 160 248 16 "" max=31
label l7 24 184 64 16 "Key:"
edit key 96 184 248 16 "" max=31
label l8 24 208 64 16 "Done:"
edit done 96 208 248 16 "" max=31
button ok 104 248 80 16 "OK" default close
button cancel 216 248 80 16 "Cancel" cancel
