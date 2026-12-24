form newprj "New project" dialog 440 336
label l1 16 16 64 16 "Name:"
edit name 80 16 64 16 "" max=8
box what 16 56 200 144 "Kind of program"
radio text 32 72 176 16 "Text program"
radio form 32 90 176 16 "One form" checked
radio doc 32 108 176 16 "Single document"
radio docs 32 126 176 16 "Several documents"
radio back 32 144 176 16 "Window + background"
radio acc 32 162 176 16 "Desk accessory"
radio gem 32 180 176 16 "GEM by hand"
box kind 16 208 200 88 "Written in"
radio asm 32 224 104 16 "Assembler"
radio basic 136 224 72 16 "BASIC"
radio c 32 248 176 16 "C" checked
radio mixed 32 272 176 16 "Mixed: all of them"
box cpu 232 56 192 112 "Runs on"
radio p000 248 72 168 16 "Every Atari" checked
radio p030 248 96 168 16 "68030"
radio p882 248 120 168 16 "68030 + 68882"
radio p040 248 144 168 16 "68040"
box opt 232 208 192 88 "Multitasking"
check multi 248 224 168 16 "Dialogs in" checked
label l2 272 240 152 16 "windows, so that"
label l3 272 256 152 16 "other programs"
label l4 272 272 152 16 "carry on"
button ok 120 308 80 16 "OK" default close
button cancel 240 308 80 16 "Cancel" cancel
