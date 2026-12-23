form main "Widgets" window 448 272 open=main_opened
label l1 16 16 64 16 "Colour:"
combo colour 88 16 128 16 "Red\nGreen\nBlue" change=colour_change
label l2 232 16 64 16 "Type:"
combo kind 296 16 136 16 "Atari\nFalcon\nTT\nHades\nMilan\nFireBee\nSuska\nMiSTer\nMegaST\nMegaSTE\nStacy\nBook" max=12 change=kind_change
label l3 16 48 64 16 "Number:"
spin number 88 48 96 16 "0 20 2" change=number_change
label l4 232 48 64 16 "Volume:"
slider volume 296 48 136 16 "0 100" change=volume_change
progress done 88 80 344 16 "0 200"
tabs pages 16 112 416 96 "First\nSecond\nThird" change=page_change
label p1 32 152 160 16 "On the first page" page=1
edit name 32 176 160 16 "Jack" page=1 max=20
label p2 32 152 160 16 "On the second page" page=2
check sound 32 176 160 16 "Sound" page=2
combo both 224 152 128 16 "Both\nNone" page=2
label info 16 224 416 16 "Ready"
button ask 16 248 96 16 "Ask..." click=ask_click
button open 128 248 96 16 "Open..." click=open_file
button work 240 248 96 16 "Work" click=work_click
