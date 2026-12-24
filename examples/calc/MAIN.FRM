; SpIDE form
form main "Calculator" window 168 208 remember key=main_key
canvas display 8 8 152 28 "" draw=display_draw
button clear 8 48 32 24 "C" tag=67 click=any_click
button back 48 48 32 24 "<" tag=60 click=any_click
button percent 88 48 32 24 "%" tag=37 click=any_click
button divide 128 48 32 24 "/" tag=47 click=any_click
button n7 8 80 32 24 "7" tag=55 click=any_click
button n8 48 80 32 24 "8" tag=56 click=any_click
button n9 88 80 32 24 "9" tag=57 click=any_click
button times 128 80 32 24 "*" tag=42 click=any_click
button n4 8 112 32 24 "4" tag=52 click=any_click
button n5 48 112 32 24 "5" tag=53 click=any_click
button n6 88 112 32 24 "6" tag=54 click=any_click
button minus 128 112 32 24 "-" tag=45 click=any_click
button n1 8 144 32 24 "1" tag=49 click=any_click
button n2 48 144 32 24 "2" tag=50 click=any_click
button n3 88 144 32 24 "3" tag=51 click=any_click
button plus 128 144 32 24 "+" tag=43 click=any_click
button n0 8 176 32 24 "0" tag=48 click=any_click
button point 48 176 32 24 "." tag=46 click=any_click
button equals 88 176 72 24 "=" tag=61 click=any_click
