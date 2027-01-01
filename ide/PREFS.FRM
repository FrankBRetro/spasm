; SpIDE form
form prefs "Preferences" dialog 440 264 modal settings
box b1 16 16 408 72 "Braces in C"
radio match 32 32 376 16 "Below each other, on lines of their own" checked
radio kr 32 56 376 16 "K&R: the opening one at the end of the line"
check align 16 104 408 16 "Indent after {, and line } up with it" checked
check describe 16 128 408 16 "Explain the parameters in new routines" checked
check colours 16 152 408 16 "Syntax colours" checked
label l1 16 184 168 16 "PC programs also go to"
edit pcdir 192 184 232 16 "" max=78 hint="A folder that Doze shows as its drive D:. Empty: DRIVE_D in the folder of Doze, if it is there"
button ok 112 224 80 16 "OK" default close
button cancel 248 224 80 16 "Cancel" cancel
