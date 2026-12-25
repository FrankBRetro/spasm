; SpIDE form
form main "Look" window 368 232 open=begin
edit name 16 16 160 16 "Ann" max=30
combo kind 192 16 160 16 "One\nTwo"
box around 16 48 160 72 "A box"
radio r1 32 64 120 16 "This" checked
radio r2 32 88 120 16 "That"
check on 192 48 120 16 "Check me" checked
spin n 192 72 80 16 "0 9 1"
slider s 192 96 160 16 "0 100 1"
list words 16 136 160 64 "Red\nGreen\nBlue"
tabs t 192 124 160 76 "First\nSecond"
button go 16 208 96 16 "Go" default
button off 128 208 96 16 "Not now" disabled
toolbar bar 240 204 112 24 "Aa!\nBb\n-\nCc" 
