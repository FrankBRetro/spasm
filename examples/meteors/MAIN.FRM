; SpIDE form
form main "Meteors" window 336 184 remember open=main_open
label l1 16 16 304 16 "Joystick in port 1, or arrows and Space"
label l2 16 40 304 16 "P  makes a pause"
label l3 16 60 304 16 "Esc ends   F9 sleeps   F10 goes behind"
label best 16 92 304 16 ""
check sound 16 116 144 16 "Sound" checked
button go 216 144 104 24 "Start" default click=start
