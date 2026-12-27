; SpIDE form
form details "On Time: Details" window 512 272 remember frame=title,close,icon
label l1 8 8 240 16 "Anna: how late she woke up"
label l2 264 8 240 16 "Ben: how late he woke up"
canvas g1 8 28 240 124 "" draw=on_graph
canvas g2 264 28 240 124 "" draw=on_graph
label a1 8 156 240 16 ""
label b1 264 156 240 16 ""
label a2 8 174 240 16 ""
label b2 264 174 240 16 ""
label l3 8 200 160 16 "They wake up every"
combo every 176 200 72 16 "10 ms\n20 ms\n50 ms" change=on_every
label l4 264 200 144 16 "A ball falls after"
combo most 416 200 88 16 "10 ms\n15 ms\n20 ms\n30 ms\n50 ms" change=on_every
label l5 8 224 136 16 "The windows:"
combo window 176 224 192 16 "Real time (-20)\nUrgent (-12)\nDisplay (-6)\nNormal (0)\nLow (8)\nIdle (20)" change=on_level
label note 8 248 496 16 "Top of the picture: 120 ms late. The clock ticks every 5 ms."
