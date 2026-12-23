form main "Easy" window 320 160 open=main_start remember
label info 16 16 288 16 "Info"
button ask 16 48 80 16 "Ask" click=ask_it
button yes 112 48 80 16 "Yes" click=yes_it
button every 208 48 80 16 "Every" click=every_it
canvas raw 16 80 96 40 "" draw=raw_draw click=raw_click
button other 208 80 80 16 "Other" click=other_show
