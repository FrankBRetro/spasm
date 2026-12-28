; SpIDE form
form main "Quartet" window 368 232 remember open=main_open
label l1 16 16 336 16 "Four threads, a quarter of the screen each."
label l2 16 32 336 16 "The more processor time, the quicker."
label l3 16 60 336 16 "1 to 4, + and -  choose, more, less"
label l4 16 76 336 16 "Esc              ends it"
label l5 16 92 336 16 "F9               back here, it sleeps"
label l6 16 108 336 16 "F10              back here, it runs on"
label how 16 136 336 16 ""
check many 16 156 336 16 "A processor for each thread"
button go 248 192 104 24 "Start" default click=start
