; SpIDE form
form main "Music" window 440 304 open=begin
toolbar bar 0 0 440 28 "=NEW.IMG ~New\n=FIND.IMG ~Find\n-\n=LEFT.IMG ~Back\n=TODAY.IMG ~Loop!\n=RIGHT.IMG ~On\n-\nSort:Name;Date" across=stretch
label l1 16 34 48 16 "Title:"
edit name 72 34 168 16 "Clair de lune" max=30 hint="What the piece is called"
label l2 256 34 40 16 "Kind:"
combo kind 304 34 120 16 "Classical\nJazz\nRock"
box around 16 66 160 88 "Quality"
radio r1 28 78 136 16 "Good" checked
radio r2 28 102 136 16 "Better"
radio r3 28 126 136 16 "Best"
check on 192 66 120 16 "In stereo" checked
check off2 192 88 120 16 "Loop"
check off3 320 66 104 16 "Fade out" disabled
spin n 320 90 80 16 "0 9 1"
slider s 192 114 232 16 "0 100 1"
progress p 192 138 232 16 "0 100 1"
table words 16 166 200 98 "Name 12\nLength 6>"
tabs t 232 166 192 98 "Notes\nCover\nWords"
list li 240 192 176 64 "Piano\nViolin\nCello\nFlute\nHarp\nOboe" page=1
button go 232 276 88 16 "Play" default click=go_it
button off 336 276 88 16 "Stop" disabled
button help 16 276 88 16 "Help..."
button no 120 276 88 16 "Cancel" cancel
label onpage 240 196 80 16 "On page 2" page=2
