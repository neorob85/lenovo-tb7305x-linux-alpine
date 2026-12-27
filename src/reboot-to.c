// SPDX-License-Identifier: GPL-2.0-only
// reboot-to [bootloader|recovery]: reboot into the given mode (reboot mode of the MT6357 RTC)
typedef long L;
static L sc(L n, L a, L b, L c, L d)
{
	register L x8 asm("x8") = n, x0 asm("x0") = a, x1 asm("x1") = b, x2 asm("x2") = c, x3 asm("x3") = d;
	asm volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3) : "memory");
	return x0;
}
__attribute__((used)) void start(L *sp)
{
	sc(81, 0, 0, 0, 0);			/* sync */
	if (sp[0] > 1)
		sc(142, 0xfee1dead, 672274793, 0xA1B2C3D4, sp[2]);	/* RESTART2 */
	else
		sc(142, 0xfee1dead, 672274793, 0x01234567, 0);
	sc(93, 1, 0, 0, 0);
}
asm(".globl _start\n_start: mov x0, sp\n bl start\n");
