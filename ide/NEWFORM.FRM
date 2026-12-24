; SpIDE form
form newform "New form" dialog 312 200
label l1 16 16 64 16 "Name:"
edit name 80 16 64 16 "" max=8
box kind 16 48 280 96 "Kind"
radio window 32 64 104 16 "Window"
radio dialog 144 64 136 16 "Dialog" checked
radio document 32 88 240 16 "Document (scrolls)"
radio about 32 112 104 16 "About box"
radio prefs 144 112 136 16 "Preferences"
button ok 64 168 80 16 "OK" default close
button cancel 168 168 80 16 "Cancel" cancel
