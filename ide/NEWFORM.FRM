form newform "New form" dialog 280 176
label l1 16 16 64 16 "Name:"
edit name 80 16 64 16 "" max=8
box kind 16 56 248 72 "Kind"
radio window 32 72 104 16 "Window"
radio dialog 144 72 104 16 "Dialog" checked
radio document 32 96 216 16 "Document (scrolls)"
button ok 48 144 80 16 "OK" default close
button cancel 152 144 80 16 "Cancel" cancel
