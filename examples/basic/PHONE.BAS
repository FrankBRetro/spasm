' A small telephone list, kept in the file PHONE.TXT

DIM name$(100),number$(100)
load_list

DO
  PRINT
  INPUT "(A)dd, (F)ind, (L)ist or (Q)uit";answer$
  SELECT UPPER$(LEFT$(answer$))
  CASE "A"
    add_entry
  CASE "F"
    INPUT "Name";wanted$
    find_entry(wanted$)
  CASE "L"
    FOR i%=1 TO count%
      show_entry(i%)
    NEXT i%
  ENDSELECT
LOOP UNTIL UPPER$(LEFT$(answer$))="Q"
save_list
END

PROCEDURE load_list
  IF EXIST("PHONE.TXT")
    OPEN "I",#1,"PHONE.TXT"
    WHILE NOT EOF(#1)
      INC count%
      LINE INPUT #1,name$(count%)
      LINE INPUT #1,number$(count%)
    WEND
    CLOSE #1
  ENDIF
RETURN

PROCEDURE save_list
  LOCAL i%
  OPEN "O",#1,"PHONE.TXT"
  FOR i%=1 TO count%
    PRINT #1,name$(i%)
    PRINT #1,number$(i%)
  NEXT i%
  CLOSE #1
RETURN

PROCEDURE add_entry
  INC count%
  INPUT "Name";name$(count%)
  INPUT "Number";number$(count%)
RETURN

PROCEDURE find_entry(part$)
  LOCAL i%,found!
  FOR i%=1 TO count%
    IF INSTR(UPPER$(name$(i%)),UPPER$(part$))
      show_entry(i%)
      found!=TRUE
    ENDIF
  NEXT i%
  IF NOT found!
    PRINT "Nobody is called ";part$
  ENDIF
RETURN

PROCEDURE show_entry(i%)
  PRINT name$(i%);TAB(25);number$(i%)
RETURN
