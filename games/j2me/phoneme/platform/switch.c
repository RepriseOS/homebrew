/* Each cooperative context saves ten words so the AAPCS stack stays aligned. */
__asm__(".arm\n.text\n.align 2\n.global ipod_switch\n.type ipod_switch,%function\nipod_switch:\n"
        "push {r3-r11,lr}\nstr sp,[r0]\nldr sp,[r1]\npop {r3-r11,pc}\n");
