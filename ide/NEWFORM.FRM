; SpIDE form
form newform "New form" dialog 312 224
label l1 16 16 64 16 "Name:"
edit name 80 16 64 16 "" max=8
box kind 16 48 280 120 "Kind"
radio window 32 64 104 16 "Window"
radio dialog 144 64 136 16 "Dialog" checked
radio document 32 88 104 16 "Document"
radio tool 144 88 136 16 "Tool window"
radio desktop 32 112 112 16 "Background"
radio about 32 136 104 16 "About box"
radio prefs 144 136 136 16 "Preferences"
button ok 64 192 80 16 "OK" default close
button cancel 168 192 80 16 "Cancel" cancel
