; SpIDE form
form menued "Menu bar" dialog 560 288
list list 16 16 232 216 "" change=mbar_pick
label l1 264 16 64 16 "Text:"
edit text 344 16 200 16 "" max=24
label l2 264 40 80 16 "Shortcut:"
edit short 344 40 48 16 "" max=6
label l4 264 64 80 16 "Opens:"
combo opens 344 64 200 16 "(no form)"
label l3 264 88 80 16 "Routine:"
edit click 344 88 200 16 "" max=25
radio title 264 112 80 16 "Title"
radio item 352 112 80 16 "Entry" checked
radio line 440 112 80 16 "Line"
check grey 264 136 104 16 "Greyed"
check tick 384 136 104 16 "Ticked"
button add 264 168 80 16 "Add" click=mbar_add
button change 360 168 80 16 "Change" click=mbar_change
button del 456 168 80 16 "Delete" click=mbar_delete
button up 264 200 80 16 "Up" click=mbar_up
button down 360 200 80 16 "Down" click=mbar_down
button code 456 200 80 16 "Code..." click=mbar_code
button ok 184 256 80 16 "OK" default close
button cancel 296 256 80 16 "Cancel" cancel
