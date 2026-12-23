/* SPTEST.REX - tests SpIDE and a program made with it on a real AES,
   through their STREX ports. Copyright (c) 2026 Francis C Bullen.
   MIT licence.
     RX SPTEST [folder of SpIDE]        (default C:\APPS\SPIDE)
   Needs MultiTOS or another multitasking system. Starts REXXD, SpIDE
   and FCap (for pictures) if they are there and not running yet. Writes
   TEST\SPTEST.LOG in SpIDE's folder; pictures go to TEST\SHOTS.
   Do not use the mouse or keyboard meanwhile.                         */
parse arg home .
if home = '' then home = 'C:\APPS\SPIDE'
rexxd = 'C:\STREX\REXXD.PRG'
fcap = 'C:\APPS\FCAP\FCAP.PRG'
options results
options failat 30                       /* RC is checked here */
passed = 0; failed = 0; shots = 0
test = home'\TEST'
if ~open('LOG', test'\SPTEST.LOG', 'W') then do
    say 'Cannot write' test'\SPTEST.LOG'
    exit 10
end
call log 'SPTEST' date() time()
call rxwindow 'HIDE'                    /* RX.PRG's own window */

mine = ~show('P', 'SPIDE.1')
if mine then do
    dir = pragma('D')
    call pragma 'D', home'\'            /* SpIDE's own folder */
    if ~start('SPIDE.1', home'\SPIDE.PRG') then do
        address command 'RUN' rexxd     /* perhaps nobody hands out ports */
        do 40 while ~show('P', 'SPIDE.1'); call delay 25; end
    end
end
if mine then call pragma 'D', dir
if ~show('P', 'SPIDE.1') then do
    call log 'SpIDE has no port. Is REXXD running?'
    call finish 10
end
if exists(fcap) then if start('FCAP.1', fcap) then do
    call makedir test'\SHOTS'
    address 'FCAP.1' 'DIR' test'\SHOTS'
    if rc = 0 then do
        address 'FCAP.1' 'NAME SPIDE'
        shots = 1
    end
end

call log '--- SpIDE: dialogs in windows'
call check 'SPIDE.1', 'VERSION', 0, '=SpIDE'
call check 'SPIDE.1', 'NONSENSE', 20
address 'SPIDE.1' 'HOME'
call log 'Started in' result            /* not SpIDE's under every AES */
call check 'SPIDE.1', 'HOME' home, 0
call check 'SPIDE.1', 'MENU New project', 0
call check 'SPIDE.1', 'FORMS', 0, 'newprj'
call check 'SPIDE.1', 'GET newprj.form', 0, '=1'
call check 'SPIDE.1', 'GET newprj.multi', 0, '=1'
call check 'SPIDE.1', 'SET name TEST', 0
call shot 'the new project dialog: One form and Multitasking are chosen'
call check 'SPIDE.1', 'CLICK text', 0
call check 'SPIDE.1', 'GET newprj.form', 0, '=0'
call check 'SPIDE.1', 'CLICK Assembler', 0
call check 'SPIDE.1', 'GET newprj.c', 0, '=0'
call shot 'the same: Text program, Assembler'
call check 'SPIDE.1', 'CLICK Assembler', 0
call check 'SPIDE.1', 'CLICK newprj.c', 0
call check 'SPIDE.1', 'CLICK newprj.form', 0
call check 'SPIDE.1', 'MENU Open', 10   /* the dialog is waiting */
call check 'SPIDE.1', 'SET name', 0
call check 'SPIDE.1', 'CLICK Cancel', 0
call check 'SPIDE.1', 'FORMS', 0, '='

call log '--- SpIDE: the file selector'
call check 'SPIDE.1', 'MENU Open', 0
call check 'SPIDE.1', 'FORMS', 0, 'file'
call check 'SPIDE.1', 'GET file.mask', 0, '=*.*'
call check 'SPIDE.1', 'CONTROLS', 0, 'name edit'
call shot 'the file selector'
call check 'SPIDE.1', 'KEY Undo', 0
call check 'SPIDE.1', 'FORMS', 0, '='

call log '--- SpIDE: a build in the background'
call check 'SPIDE.1', 'OPEN' test'\WIDGET.PRJ', 0
call check 'SPIDE.1', 'PROJECT', 0, 'WIDGET.PRJ'
call check 'SPIDE.1', 'WINDOWS', 0, 'WIDGET.PRJ'
call time 'R'
call check 'SPIDE.1', 'BUILD NOWAIT', 0
call check 'SPIDE.1', 'STATUS', 0, 'ING'
call shot 'while it builds'
answers = 0; slowest = 0
do forever                              /* SpIDE must answer meanwhile */
    before = time('E')
    address 'SPIDE.1' 'STATUS'
    if rc ~= 0 then leave
    if right(result, 3) ~= 'ING' then leave
    answers = answers + 1
    slowest = max(slowest, time('E') - before)
    if before > 1800 then leave
    call delay 25
end
call log 'Built in' time('E') 's;' answers 'answers meanwhile, the slowest after' slowest 's'
call check 'SPIDE.1', 'STATUS', 0, '=DONE'
call check 'SPIDE.1', 'OUTPUT', 0, 'Done.'
call shot 'after the build'

call log '--- SpIDE: the editor'
call check 'SPIDE.1', 'OPEN' test'\WIDGET.C', 0
call check 'SPIDE.1', 'GOTO 1', 0
call check 'SPIDE.1', 'LINE', 0, '=#include "FORMS.H"'
call check 'SPIDE.1', 'KEY Return', 0
call check 'SPIDE.1', 'GOTO 1', 0
call check 'SPIDE.1', 'TYPE int broken = ;', 0
call check 'SPIDE.1', 'LINE 1', 0, 'int broken = ;'
call check 'SPIDE.1', 'CURSOR', 0, '=1 15'
call check 'SPIDE.1', 'WINDOWS', 0, '*WIDGET.C'
call shot 'the editor: line 1 is wrong on purpose'
do 40                                   /* undo until line 1 is back */
    address 'SPIDE.1' 'LINE 1'
    if result = '#include "FORMS.H"' then leave
    address 'SPIDE.1' 'KEY Undo'
end
call check 'SPIDE.1', 'LINE 1', 0, '=#include "FORMS.H"'
call check 'SPIDE.1', 'SAVE', 0

call log '--- the program it built'
if show('P', 'WIDGET.1') then call log 'WIDGET.1 runs already: an old one?'
call check 'SPIDE.1', 'RUN', 0
do 80 while ~show('P', 'WIDGET.1'); call delay 25; end
if ~show('P', 'WIDGET.1') then call result 0, 'WIDGET.1 has started'
else do
    w = 'WIDGET.1'
    call check w, 'VERSION', 0, '=Widgets'
    call shot 'the widgets'
    call check w, 'SET colour Green', 0
    call check w, 'GET info', 0, '=Colour 1: Green'
    call check w, 'SET colour Purple', 10
    call check w, 'SET kind Vampire', 0
    call check w, 'GET info', 0, '=Type Vampire.'
    call check w, 'SET number 7', 0
    call check w, 'SET volume 40', 0
    call check w, 'GET done', 0, '=80'
    call check w, 'SET pages Second', 0
    call check w, 'CLICK sound', 0
    call check w, 'GET sound', 0, '=1'
    call shot 'the second page: Sound is ticked, Volume 40, 80%'
    call check w, 'CLICK Work', 0
    do 40
        address value w; 'GET info'; address
        if result = 'Worked' then leave
        call delay 10
    end
    call check w, 'GET info', 0, '=Worked'

    call log '--- a dialog, an alert and a file selector, SpIDE beside them'
    call check w, 'CLICK Ask...', 0
    call check w, 'FORMS', 0, 'ask'
    call check w, 'SET main.number 9', 0        /* not modal */
    call shot 'a dialog beside the window'
    call check w, 'CLICK yes', 0
    call check w, 'GET info', 0, '=The answer is 2'
    call check w, 'MENU Alert', 0
    call check w, 'FORMS', 0, 'alert'
    call check w, 'CLICK main.ask', 10
    call check 'SPIDE.1', 'MENU Find', 0        /* and SpIDE opens one too */
    call check 'SPIDE.1', 'FORMS', 0, 'find'
    call shot 'an alert, and a dialog of SpIDE'
    call check 'SPIDE.1', 'KEY Undo', 0
    call check w, 'CLICK Maybe', 0
    call check w, 'GET info', 0, '=Button 3'
    call check w, 'MENU Open', 0
    call check w, 'FORMS', 0, 'file'
    call check w, 'CLICK file.cancel', 0
    call check w, 'GET info', 0, '=File: none'
    call check w, 'QUIT', 0
    do 20 while show('P', w); call delay 10; end
    call result ~show('P', w), 'the program has ended and its port is gone'
end
if mine then do
    call check 'SPIDE.1', 'QUIT', 0
    do 20 while show('P', 'SPIDE.1'); call delay 10; end
    call result ~show('P', 'SPIDE.1'), 'SpIDE has ended'
end
if failed > 0 then call finish 5
call finish 0

/* ---- helpers ---- */
start: procedure                        /* a program with that port? */
    parse arg port, prog
    if show('P', port) then return 1
    address command 'RUN' prog
    do 40 while ~show('P', port); call delay 25; end
    return show('P', port)

/* check port, command, rc [, text]: =text is the whole result */
check:
    parse arg c_port, c_cmd, c_rc, c_text
    result = ''
    address value c_port
    c_cmd
    c_got = rc
    c_res = ''
    if symbol('RESULT') = 'VAR' then c_res = result
    address
    c_ok = c_got = c_rc
    if arg() > 3 then do
        if left(c_text, 1) = '=' then c_ok = c_ok & c_res == substr(c_text, 2)
        else c_ok = c_ok & pos(c_text, c_res) > 0
    end
    c_line = c_port c_cmd
    if ~c_ok then do
        c_line = c_line '-> RC' c_got 'not' c_rc', result <'translate(c_res, '/', '0A'x)'>'
        if arg() > 3 then c_line = c_line 'not <'c_text'>'
        if c_got = 10 then do
            address value c_port
            'ERROR'
            if rc = 0 then c_line = c_line '('result')'
            address
        end
    end
    call result c_ok, c_line
    return

result:
    parse arg r_ok, r_line
    if r_ok then passed = passed + 1
    else failed = failed + 1
    call log word('FAIL ok', r_ok + 1) r_line
    return

shot:
    parse arg s_text
    if ~shots then return
    call delay 40                       /* time to redraw */
    address 'FCAP.1' 'CAPTURE'
    if rc = 0 then call log 'Picture' result':' s_text
    else call log 'No picture:' s_text
    return

log:
    parse arg l_line
    say l_line
    call writeln 'LOG', l_line
    return

finish:
    parse arg f_rc
    call log passed 'passed,' failed 'failed'
    call close 'LOG'
    call delay 100                      /* the others redraw first */
    call rxwindow 'SHOW'
    exit f_rc
