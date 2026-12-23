PROCEDURE main_start
  runs%=VAL(SETTING$("runs","0"))+1
  SETTING "runs",STR$(runs%)
  main_info.text$="Run "+STR$(runs%)
RETURN

PROCEDURE ask_it
  a$=ASKTEXT$("Which computer?","Atari")
  IF a$>""
    main_info.text$="It is "+a$
  ENDIF
RETURN

PROCEDURE yes_it
  IF YES("Is this a question that is long enough to be folded?")
    main_info.text$="Yes"
  ELSE
    main_info.text$="No"
  ENDIF
RETURN

PROCEDURE every_it
  EVERY 100,tick
RETURN

PROCEDURE tick
  INC ticks%
  main_info.text$="Tick "+STR$(ticks%)
  IF ticks%=3
    EVERY 0
  ENDIF
RETURN

PROCEDURE raw_draw
  COLOR RED
  PBOX 0,0,9,9
RETURN

PROCEDURE raw_click
  SAY "Work area 320 160 is what the C version says here."
RETURN

PROCEDURE other_show
  other.show
RETURN
