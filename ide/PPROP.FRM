form pprop "Project settings" dialog 416 288
label l1 16 16 96 16 "Name:"
edit name 120 16 160 16 "" max=20
label l2 16 40 96 16 "About:"
edit about 120 40 280 16 "" max=30
edit about2 120 64 280 16 "" max=30
label l3 16 88 96 16 "At start:"
edit init 120 88 248 16 "" max=30
box kind 16 120 184 104 "Written in"
radio asm 32 136 160 16 "Assembler"
radio c 32 160 160 16 "C" checked
radio mixed 32 184 160 16 "C + assembler"
box cpu 216 120 184 104 "Runs on"
radio p000 232 128 160 16 "Every Atari" checked
radio p030 232 152 160 16 "68030"
radio p882 232 176 160 16 "68030 + 68882"
radio p040 232 200 160 16 "68040"
check multi 16 232 368 16 "Multitasking: alerts and selectors in windows"
button ok 112 256 80 16 "OK" default close
button cancel 224 256 80 16 "Cancel" cancel
