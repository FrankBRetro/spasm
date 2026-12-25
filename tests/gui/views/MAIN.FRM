; SpIDE form
form main "Main" window 320 160 sizable open=main_open resize=main_resize
box box 8 8 304 112 "Two" across=stretch down=stretch
list left 16 24 136 88 "One\nTwo" across=share down=stretch
list right 160 24 136 88 "Three\nFour" across=share down=stretch
label say 8 136 160 16 "-" down=bottom
button hide 216 136 80 16 "Hide" across=right down=bottom click=main_toggle
