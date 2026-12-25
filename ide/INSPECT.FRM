; SpIDE form
form insp "Inspector" window 256 304 sizable remember tool open=insp_open done=insp_done key=insp_key front=insp_front
combo item 0 0 256 16 "" across=stretch change=insp_choose
tabs pages 0 20 256 244 "Properties\nEvents" across=stretch down=stretch change=insp_page
table props 4 44 248 216 "Property:14\nValue:20" across=stretch down=stretch click=insp_twice change=insp_row
edit value 4 268 216 16 "" across=stretch down=bottom
button more 224 268 28 16 "..." across=right down=bottom click=insp_act
label hint 4 286 248 16 "" across=stretch down=bottom
