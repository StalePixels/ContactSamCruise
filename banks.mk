# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.

# The bank rules use the file list code of the Makefile that sp.py new writes.
ifndef sp_lst_srcs
$(error banks.mk needs the Makefile of framework 0.2.0 or later. Run tools/sp_upgrade.py of the framework in this folder)
endif

SP_TYPE := nex
SP_LIB := lib/gitinit2gameshit
SP_BANK_NAMES := load folk sam view
SP_BANK_load := 17
SP_BANK_folk := 22
SP_BANK_sam := 23
SP_BANK_view := 16
SP_PAGE_NAMES := boot disk
SP_PAGE_boot := 40
SP_PAGE_disk := 41

# Each page is linked at 0xC000, where sp_far8 runs it.
SP_PRAGMAS := -pragma-define:CRT_ORG_BANK_20_L=0xC000 -pragma-define:CRT_ORG_BANK_20_H=0xC000

# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).
Q ?= @
SAY ?= @echo

# Data files placed by sp.py asset add: a change to one compiles its list again.
SP_ASSETS_main := 
SP_ASSETS_load := 
SP_ASSETS_folk := 
SP_ASSETS_sam := 
SP_ASSETS_view := 
SP_ASSETS_boot := 
SP_ASSETS_disk := 

# A bank is compiled only when its list has a file that main memory does not.
# SP_SRCS_NAME is set in the Makefile, after it includes banks.mk.
SP_BANK_OBJS =

# Bank load: 16K bank 17, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_load)),$(TMP_DIR)/bank_load.o)
$(TMP_DIR)/bank_load.o: $(call sp_lst_files,src/load/load.lst) $(SP_ASSETS_load) $(DEPS) | dirs
	$(SAY) "  CC    bank load (src/load/load.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_17 --constsegBANK_17 \
		--datasegBANK_17 --bsssegBANK_17 \
		$(SP_SRCS_load) -o$@

# Bank folk: 16K bank 22, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_folk)),$(TMP_DIR)/bank_folk.o)
$(TMP_DIR)/bank_folk.o: $(call sp_lst_files,src/folk/folk.lst) $(SP_ASSETS_folk) $(DEPS) | dirs
	$(SAY) "  CC    bank folk (src/folk/folk.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_22 --constsegBANK_22 \
		--datasegBANK_22 --bsssegBANK_22 \
		$(SP_SRCS_folk) -o$@

# Bank sam: 16K bank 23, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_sam)),$(TMP_DIR)/bank_sam.o)
$(TMP_DIR)/bank_sam.o: $(call sp_lst_files,src/sam/sam.lst) $(SP_ASSETS_sam) $(DEPS) | dirs
	$(SAY) "  CC    bank sam (src/sam/sam.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_23 --constsegBANK_23 \
		--datasegBANK_23 --bsssegBANK_23 \
		$(SP_SRCS_sam) -o$@

# Bank view: 16K bank 16, at 0xC000 when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_view)),$(TMP_DIR)/bank_view.o)
$(TMP_DIR)/bank_view.o: $(call sp_lst_files,src/view/view.lst) $(SP_ASSETS_view) $(DEPS) | dirs
	$(SAY) "  CC    bank view (src/view/view.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_16 --constsegBANK_16 \
		--datasegBANK_16 --bsssegBANK_16 \
		$(SP_SRCS_view) -o$@

# Page boot: 8K page 40 (first half of 16K bank 20), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_boot)),$(TMP_DIR)/page_boot.o)
$(TMP_DIR)/page_boot.o: $(call sp_lst_files,src/boot/boot.lst) $(SP_ASSETS_boot) $(DEPS) | dirs
	$(SAY) "  CC    page boot (src/boot/boot.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_20_L --constsegBANK_20_L \
		--datasegBANK_20_L --bsssegBANK_20_L \
		$(SP_SRCS_boot) -o$@

# Page disk: 8K page 41 (second half of 16K bank 20), at 0xC000 to 0xDFFF when mapped.
SP_BANK_OBJS += $(if $(strip $(SP_SRCS_disk)),$(TMP_DIR)/page_disk.o)
$(TMP_DIR)/page_disk.o: $(call sp_lst_files,src/disk/disk.lst) $(SP_ASSETS_disk) $(DEPS) | dirs
	$(SAY) "  CC    page disk (src/disk/disk.lst)"
	$(Q)$(CC) $(CFLAGS) -c \
		--codesegBANK_20_H --constsegBANK_20_H \
		--datasegBANK_20_H --bsssegBANK_20_H \
		$(SP_SRCS_disk) -o$@
