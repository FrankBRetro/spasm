form main "Pictures" window 384 176 sizable remember
image sun 16 8 64 48 "SUN.IMG" click=sun_click
image other 96 8 80 48 "SUN2.IMG"
image mono 192 8 64 48 "MONO.IMG\nSUN2.IMG\n"
canvas view 272 8 96 48 "" across=stretch draw=view_draw
label l1 16 72 48 16 "Name:"
edit name 72 72 160 16 "" max=30 across=stretch
list list 16 96 224 48 "One\nTwo\nThree\nFour\nFive\nSix\nSeven\nEight" across=stretch down=stretch
check on 256 96 112 16 "At right" across=right
button mid 144 152 80 16 "Middle" across=centre down=bottom click=mid_click
button ok 288 152 80 16 "Corner" across=right down=bottom click=ok_click
