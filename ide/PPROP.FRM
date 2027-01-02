form pprop "Project settings" dialog 416 368
label l1 16 16 96 16 "Name:"
edit name 120 16 160 16 "" max=20
label l2 16 40 96 16 "Version:"
edit version 120 40 96 16 "" max=12
label l4 16 64 96 16 "About box:"
button aboutbox 120 64 80 16 "Edit" close
label l3 16 88 96 16 "At start:"
edit init 120 88 248 16 "" max=30
box kind 16 120 184 112 "Written in"
radio asm 32 136 96 16 "Assembler"
radio basic 128 136 72 16 "BASIC"
radio c 32 160 160 16 "C" checked
radio mixed 32 184 160 16 "Mixed"
box cpu 216 120 184 112 "Runs on"
combo target 232 136 152 16 "Every Atari\n68030\n68030 + 68882\n68040\nPC GEM, 8086\nPC GEM, 386\nPC GEM, 386+387\nNative, on SpriNTtoMac" hint="Every Atari: 68000. 8086: every PC; 386: 32 bits. Native: Ataris and the Mac in one file"
label l5 232 168 160 16 "A PC: GEM, or DOS"
label l6 232 184 160 16 "for text programs."
check multi 16 240 368 16 "Multitasking: dialogs in windows"
box parts 16 264 384 64 "Also in the program"
check hints 32 272 160 16 "Hints"
check keys 216 272 176 16 "Keyboard for all"
check themes 32 292 160 16 "Themes" click=pprop_themed
check looks 216 292 184 16 "Other systems' looks"
check glass 32 310 176 16 "See-through windows" hint="On SpriNTtoMac one can see what is below the windows"
check svg 216 310 176 16 "SVG for pictures" hint="SAVE.SVG beside SAVE.IMG: SpriNTtoMac shows that one"
button ok 112 340 80 16 "OK" default close
button cancel 224 340 80 16 "Cancel" cancel
