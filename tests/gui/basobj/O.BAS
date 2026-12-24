' icons, a table, files and a tool bar in BASIC
PROCEDURE back_open
  main.show
RETURN
PROCEDURE main_open
  main_table.text$="Pear"+CHR$(9)+"100"+CHR$(10)+"Fig"+CHR$(9)+"9"
RETURN
PROCEDURE disk_click
  main_say.text$="Opened "+ME.text$
RETURN
PROCEDURE disk_change
  main_say.text$="Picked "+ME.text$
RETURN
PROCEDURE bar_click
  main_say.text$="Button "+STR$(ME.value%)
  IF ME.value%<2
    main_pages.value%=ME.value%
  ENDIF
RETURN
PROCEDURE table_change
  main_say.text$="Row "+STR$(ME.value%)+" "+ME.line$
RETURN
PROCEDURE files_change
  main_say.text$="Folder "+ME.text$
RETURN
