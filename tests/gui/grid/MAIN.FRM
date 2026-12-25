form main "Grid" window 360 224 sizable open=main_open
label what 8 4 200 16 ""
button go 240 4 104 16 "=SAVE.IMG Save" click=save_it
grid cells 0 24 360 136 "60 30 6" bar across=stretch down=stretch change=moved
canvas chart 0 160 360 64 "" across=stretch down=bottom draw=chart_draw
