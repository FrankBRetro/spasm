; SpIDE form
form main "Objects" window 400 224 sizable open=main_open drop=main_drop
toolbar bar 0 0 400 24 "Rows?\nIcons?\n-\n=*disk\nBold!\nStyle:Plain;Big\nOther" across=stretch click=bar_click
pages pages 0 24 400 176 "Table\nSecond" across=stretch down=stretch
table table 0 24 400 176 "Name:12\nSize:8>\nWhat:12" page=1 across=stretch down=stretch click=table_click change=table_change
icon inner 16 40 72 48 "Inner\n*program" page=2 click=sun_click
label second 120 48 160 16 "The second page" page=2
label say 0 204 384 16 "-" across=stretch down=bottom
