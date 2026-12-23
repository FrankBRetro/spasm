' Guess the number

RANDOMIZE
PRINT "I am thinking of a number from 1 to 100."
secret%=RANDOM(100)+1

REPEAT
  INPUT "Your guess";guess%
  INC tries%
  IF guess%<secret%
    PRINT "Too low."
  ELSE IF guess%>secret%
    PRINT "Too high."
  ENDIF
UNTIL guess%=secret%

PRINT "Right! You needed ";tries%;" tries."
PRINT @opinion$(tries%)
PRINT "Press a key."
key%=INP(2)
END

FUNCTION opinion$(n%)
  SELECT n%
  CASE 1 TO 4
    RETURN "That was quick."
  CASE 5 TO 7
    RETURN "Well done."
  DEFAULT
    RETURN "Try halving the range each time."
  ENDSELECT
ENDFUNC
