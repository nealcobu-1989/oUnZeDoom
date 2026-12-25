/* SPDX-License-Identifier: GPL-3.0-or-later
 * Linker script for the relocatable link of one game module (isolate_module.sh). It gathers the module's writable
 * data and its bss into one .data and one .bss section each, between marker symbols, so the engine can reset them
 * when it loads the module again. Sections it does not name keep their names (text, rodata...). */
SECTIONS
{
	.data : {
		__ounze_mod_data_start = .;
		*(.data .data.* .gnu.linkonce.d.*)
		. = ALIGN(16);
		__ounze_mod_data_end = .;
	}
	.bss : {
		__ounze_mod_bss_start = .;
		*(.bss .bss.* .gnu.linkonce.b.* COMMON)
		. = ALIGN(16);
		__ounze_mod_bss_end = .;
	}
}
