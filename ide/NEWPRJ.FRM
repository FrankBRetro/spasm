form newprj "New project" dialog 400 240
label l1 16 16 64 16 "Name:"
edit name 80 16 64 16 "" max=8
box kind 16 56 176 104 "Written in"
radio asm 32 72 152 16 "Assembler"
radio c 32 96 152 16 "C" checked
radio mixed 32 120 152 16 "C + assembler"
box cpu 208 56 176 104 "Runs on"
radio p000 224 64 152 16 "Every Atari" checked
radio p030 224 88 152 16 "68030"
radio p882 224 112 152 16 "68030 + 68882"
radio p040 224 136 152 16 "68040"
check forms 208 16 176 16 "GEM forms" checked
check multi 16 168 368 16 "Multitasking: alerts and selectors in windows" checked
button ok 104 208 80 16 "OK" default close
button cancel 216 208 80 16 "Cancel" cancel
