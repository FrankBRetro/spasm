; SpIDE form
form main "Things" window 400 224 open=main_open
toolbar bar 0 0 400 24 "Rows\nFolder\nBold!\nStyle:Plain;Big" click=bar_click
pages pages 0 24 400 176 "Table\nFiles"
table table 0 24 400 176 "Name:12\nSize:8>" page=1 change=table_change
files files 0 24 400 176 "C:\\" page=2 change=files_change
label say 8 204 384 16 "-"
