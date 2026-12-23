form menued "Menu bar" dialog 560 264
list list 16 16 232 192 "" change=mbar_pick
label l1 264 16 64 16 "Text:"
edit text 344 16 200 16 "" max=24
label l2 264 40 80 16 "Shortcut:"
edit short 344 40 48 16 "" max=6
label l3 264 64 80 16 "Routine:"
edit click 344 64 200 16 "" max=25
radio title 264 96 80 16 "Title"
radio item 352 96 80 16 "Entry" checked
radio line 440 96 80 16 "Line"
button add 264 136 80 16 "Add" click=mbar_add
button change 360 136 80 16 "Change" click=mbar_change
button del 456 136 80 16 "Delete" click=mbar_delete
button up 264 176 80 16 "Up" click=mbar_up
button down 360 176 80 16 "Down" click=mbar_down
button ok 184 232 80 16 "OK" default close
button cancel 296 232 80 16 "Cancel" cancel
