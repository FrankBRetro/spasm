; SpIDE form
form main "On Time" window 512 336 remember frame=title,close,icon
label l1 8 8 496 16 "Both must be there to catch a ball, three times a second."
label n1 8 32 48 16 "Anna"
combo first 56 32 192 16 "Real time: goes first\nUrgent\nDisplay: early\nNormal: takes turns\nLow: after others\nIdle: comes last" change=on_level
label n2 264 32 48 16 "Ben"
combo second 312 32 192 16 "Real time: goes first\nUrgent\nDisplay: early\nNormal: takes turns\nLow: after others\nIdle: comes last" change=on_level
canvas c1 8 56 240 160 "" draw=on_draw
canvas c2 264 56 240 160 "" draw=on_draw
label a1 8 220 240 16 ""
label b1 264 220 240 16 ""
label l3 8 252 176 16 "How busy is the Atari?"
slider load 192 252 200 16 "0 8" change=on_load
label busy 400 252 104 16 ""
check tick 8 304 136 16 "Let me hear it" click=on_tick
button more 152 300 104 24 "Details..." click=on_more
button go 264 300 112 24 "Stop" default click=on_go
button again 392 300 112 24 "Start again" click=on_clear
label note 8 276 496 16 ""
