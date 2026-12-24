; SpIDE form
form prefs "Preferences" dialog 440 232 modal settings
box b1 16 16 408 72 "Braces in C"
radio match 32 32 376 16 "Below each other, on lines of their own" checked
radio kr 32 56 376 16 "K&R: the opening one at the end of the line"
check align 16 104 408 16 "Indent after {, and line } up with it" checked
check describe 16 128 408 16 "Explain the parameters in new routines" checked
check colours 16 152 408 16 "Syntax colours" checked
button ok 112 192 80 16 "OK" default close
button cancel 248 192 80 16 "Cancel" cancel
