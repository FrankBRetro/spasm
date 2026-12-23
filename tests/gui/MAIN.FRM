form main "Demo form" window 400 232 open=main_open
label l1 16 16 80 16 "Name:"
edit name 72 16 200 16 "Atari" max=20 change=name_change
label echo 288 16 96 16 "Atari"
check big 16 40 160 16 "Big letters" checked click=big_click
box colour 16 72 120 80 "Colour"
radio red 24 88 100 16 "Red" checked click=colour_click
radio green 24 112 100 16 "Green" click=colour_click
list items 152 72 120 80 "One\nTwo\nThree\nFour\nFive\nSix\nSeven" change=item_change
canvas area 288 72 96 80 "" draw=area_draw click=area_click
label info 16 168 360 16 "Ready"
button half 16 200 96 16 "Half" click=half_click
button ask 128 200 96 16 "Ask..." click=ask_name
button quit 288 200 96 16 "Quit" default click=app_quit
