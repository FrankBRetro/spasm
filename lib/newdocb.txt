' Every open document has its own copy of these
DOCUMENT line$(),count%

PROCEDURE main_open                 ! a new, empty document
  DIM line$(5000)
  count%=1
  measure
RETURN

PROCEDURE main_load
  count%=0
  OPEN "I",#1,DOCPATH$
  WHILE NOT EOF(#1)
    IF count%=5000
      DOCERROR "Only 5000 lines fit into memory."
    ENDIF
    EXIT IF count%=5000
    INC count%
    LINE INPUT #1,line$(count%)
  WEND
  CLOSE #1
  count%=MAX(count%,1)
  measure
RETURN

PROCEDURE main_save
  LOCAL i%
  OPEN "O",#1,DOCPATH$
  FOR i%=1 TO count%
    PRINT #1,line$(i%)
  NEXT i%
  CLOSE #1
RETURN

PROCEDURE main_draw                 ! 0,0 is the top left of the document
  LOCAL i%,high%
  FONT 1
  high%=TEXTHEIGHT
  FOR i%=AREAY DIV high%+1 TO MIN(count%,(AREAY+AREAH) DIV high%+1)
    TEXT 8,(i%-1)*high%,line$(i%)
  NEXT i%
RETURN

PROCEDURE main_key                  ! writes at the end of the text
  LOCAL c$
  c$=KEY$
  IF ASC(c$)=13 AND count%<5000
    INC count%
    measure
  ELSE IF ASC(c$)=8 AND line$(count%)>""
    line$(count%)=LEFT$(line$(count%),LEN(line$(count%))-1)
  ELSE IF ASC(c$)=8 AND count%>1
    DEC count%
    measure
  ELSE IF ASC(c$)>=32
    line$(count%)=line$(count%)+c$
  ELSE
    RETURN                          ! the arrows scroll by themselves
  ENDIF
  KEYUSED
  CHANGED
  FONT 1
  REDRAW 0,(count%-1)*TEXTHEIGHT,10000,2*TEXTHEIGHT
  DOCSHOW 0,(count%-1)*TEXTHEIGHT,1,TEXTHEIGHT
RETURN

PROCEDURE measure                   ! tells the window how big the document is
  FONT 1
  DOCSIZE 80*TEXTWIDTH("M")+16,count%*TEXTHEIGHT
  DOCSTEP TEXTWIDTH("M"),TEXTHEIGHT
RETURN
