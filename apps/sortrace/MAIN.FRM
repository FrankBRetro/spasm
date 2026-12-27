; SpIDE form
form main "Sort Race" window 512 320 remember frame=title,close,icon
label n1 8 4 160 16 "Bubble"
canvas c1 8 20 160 80 "" draw=on_draw
label t1 8 102 160 16 ""
label n2 176 4 160 16 "Selection"
canvas c2 176 20 160 80 "" draw=on_draw
label t2 176 102 160 16 ""
label n3 344 4 160 16 "Insertion"
canvas c3 344 20 160 80 "" draw=on_draw
label t3 344 102 160 16 ""
label n4 8 122 160 16 "Shell"
canvas c4 8 138 160 80 "" draw=on_draw
label t4 8 220 160 16 ""
label n5 176 122 160 16 "Heap"
canvas c5 176 138 160 80 "" draw=on_draw
label t5 176 220 160 16 ""
label n6 344 122 160 16 "Quick"
canvas c6 344 138 160 80 "" draw=on_draw
label t6 344 220 160 16 ""
label l1 8 244 48 16 "Bars:"
combo order 64 244 192 16 "Shuffled\nBackwards\nNearly sorted\nFew values" change=on_order
label l2 272 244 56 16 "Speed:"
slider speed 328 244 176 16 "1 100" change=on_speed
label l3 8 272 40 16 "Run:"
combo how 64 272 192 16 "All at the same time\nOne after another" change=on_how
check flat 272 272 88 16 "Flat out" click=on_speed
label note 8 298 496 16 ""
button go 372 268 60 24 "Start" default click=on_start
button halt 444 268 60 24 "Stop" disabled click=on_stop
