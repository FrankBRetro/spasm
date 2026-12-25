; SpIDE form
form lister "Files" window 384 192 sizable
toolbar bar 0 0 384 24 "Up\n-\nText?\nIcons?\n-\nNew folder\nDelete" across=stretch click=lister_pressed
files files 0 24 384 168 "" bar across=stretch down=stretch click=lister_open change=lister_change
