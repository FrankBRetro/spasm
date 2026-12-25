; SpIDE form
form main "Charts" window 600 340 open=main_open
canvas pie 8 8 288 140 "" draw=pie_draw click=pie_click
canvas bars 304 8 288 140 "" draw=bars_draw
canvas months 8 156 288 160 "" draw=months_draw
table list 304 156 288 160 "Kind:14\nCost:12>" change=list_change
label said 8 320 400 16 "-"
