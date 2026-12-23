' The demo in DEMO.C, in BASIC
DECLARE FUNCTION half%(n%)          ! in HALF.S
number%=100

PROCEDURE main_open
  main_info.text$="Opened"
RETURN

PROCEDURE name_change
  main_echo.text$=ME.text$
RETURN

PROCEDURE big_click
  main_info.text$="Big: "+STR$(ME.value%)
RETURN

PROCEDURE colour_click
  IF main_red.value%
    main_info.text$="Red"
  ELSE
    main_info.text$="Green"
  ENDIF
  main_area.redraw
RETURN

PROCEDURE item_change
  main_info.text$="Item "+STR$(ME.value%)+": "+ME.line$
RETURN

PROCEDURE area_draw
  IF main_red.value%
    COLOR RED
  ELSE
    COLOR GREEN
  ENDIF
  PELLIPSE 40,30,30,18
  COLOR BLACK
  CIRCLE 80,60,10
  BOX 5,5,20,12
  LINE 0,0,20,60
  TEXT 60,4,"Hat"
RETURN

PROCEDURE area_click
  main_info.text$="At "+STR$(MOUSEX)+","+STR$(MOUSEY)
RETURN

PROCEDURE half_click
  number%=half%(number%)
  main_info.text$="Half is "+STR$(number%)
RETURN

PROCEDURE ask_name
  IF ask.ask
    main_info.text$="Hello "+ask_answer.text$+"!"
  ELSE
    main_info.text$="Cancelled"
  ENDIF
RETURN

PROCEDURE toggle_sound
  LOCAL a%(),k%
  DIM a%(3)
  ALERT 2,"This is a longer question that has to be folded. Go on?",1,"Yes|No",k%
  IF k%=1
    a%(4)=1
  ENDIF
RETURN
