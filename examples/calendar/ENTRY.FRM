; SpIDE form
form entry "New entry" dialog 320 128 modal done=entry_done
label l1 16 16 48 16 "Day:"
date day 72 16 176 20 ""
label l2 16 52 48 16 "What:"
edit what 72 52 232 16 "" max=40
check red 72 72 144 16 "Important"
button ok 72 96 80 16 "OK" default close
button cancel 168 96 80 16 "Cancel" cancel
