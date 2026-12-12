DM_ROOT ?= $(HOME)/dm-work
CFLAGS=-O1 -g -Wall -Wno-unused-function
MOVIE_FFMPEG ?= 0
MOVIE_PREFIX ?=
ifeq ($(MOVIE_FFMPEG),1)
ifneq ($(MOVIE_PREFIX),)
# FFMPEG 静态库配置。
CFLAGS += -DDM_MOVIE_FFMPEG=1 -I$(MOVIE_PREFIX)/include
MOVIE_LIBS = $(MOVIE_PREFIX)/lib/libavformat.a $(MOVIE_PREFIX)/lib/libavcodec.a $(MOVIE_PREFIX)/lib/libswscale.a $(MOVIE_PREFIX)/lib/libavutil.a
else
MOVIE_PACKAGES = libavformat libavcodec libavutil libswscale
ifeq ($(shell pkg-config --exists $(MOVIE_PACKAGES) && echo yes),)
$(error MOVIE_FFMPEG=1 requires pkg-config and FFmpeg development libraries, or MOVIE_PREFIX pointing to a static FFmpeg build)
endif
CFLAGS += -DDM_MOVIE_FFMPEG=1 $(shell pkg-config --cflags $(MOVIE_PACKAGES))
MOVIE_LIBS = $(shell pkg-config --libs $(MOVIE_PACKAGES))
endif
endif
# 服务层接管 hle_*.c 按通配纳入：新增文件不改这一行（免合并冲突）
# 一行一个、按字母序（先本目录的，再 ../ 开头的，最后是通配那一项）：加源文件时插到自己的位置，别的分支加的在别的行，变基不再整行冲突
# The service-layer hle_*.c files are included by wildcard: adding a file does not change this line (no merge conflicts)
# One per line, in alphabetical order (first those in this directory, then those starting with ../, the wildcard entry last): insert a new source file at its own place; files added on other branches are on other lines, so rebasing no longer conflicts on the whole line
SRC=\
	crash.c \
	diag.c \
	entry.S \
	hle.c \
	loader.c \
	main.c \
	memstat.m \
	romfs_validate.c \
	dm_actions.c \
	dm_autobuff.c \
	dm_beltauto.c \
	dm_bossrush.c \
	dm_bright.c \
	dm_cam.c \
	dm_cloudsync.c \
	dm_cursor.c \
	dm_cursor_item.c \
	dm_custom.c \
	dm_dropfilter.c \
	dm_drophaptic.c \
	dm_elysium.c \
	dm_freetp.c \
	dm_hud.c \
	dm_i18n.c \
	dm_kills.c \
	dm_lootfilter.c \
	dm_movie_decode.c \
	dm_namegen.c \
	dm_padmode.c \
	dm_pages.c \
	dm_potpick.c \
	dm_pouch.c \
	dm_port.c \
	dm_cloudmerge.c \
	dm_respec.c \
	dm_rift.c \
	dm_rift_ui.c \
	dm_runeword.c \
	dm_rwlv_core.c \
	dm_shoprefresh.c \
	dm_textbox.c \
	dm_textbox_core.c \
	dm_textinput.c \
	dm_townwp.c \
	dm_turnsmooth.c \
	dm_uiscreen.c \
	dm_update.c \
	dm_vault.c \
	dm_vault_ui.c \
	dm_world.c \
	dm_prof.c \
	thread.c \
	../shared/touch/dm_touch_controls.c \
	$(sort $(wildcard hle_*.c))
# NVN 空设备 + nn::vi（dm/gfx/）
# 按通配纳入 dm/gfx 与 dm/gfx/nvn 下的源（tests/ metal/ 不进宿主）：新增文件不改这一行
# NVN null device + nn::vi (dm/gfx/)
# Sources under dm/gfx and dm/gfx/nvn are included by wildcard (tests/ and metal/ do not go into the host): adding a file does not touch this line
GFX=$(sort $(wildcard ../gfx/*.c ../gfx/nvn/*.c ../gfx/nvn/*.S ../gfx/tex/*.c))
GFX_H=$(sort $(wildcard ../gfx/nvn/*.h ../gfx/nvn/include/*.h ../gfx/tex/*.h))
# 第三方：libdeflate 只编解压相关源（TACT BLTE zlib 块，hle_tact.c）
# Third party: only the decompression-related sources of libdeflate are built (TACT BLTE zlib blocks, hle_tact.c)
LIBDEFLATE=../third_party/libdeflate/lib/deflate_decompress.c ../third_party/libdeflate/lib/zlib_decompress.c ../third_party/libdeflate/lib/adler32.c ../third_party/libdeflate/lib/utils.c ../third_party/libdeflate/lib/arm/cpu_features.c
# 生成表头文件的规则
# Header generation rules
ROMFS?=$(or $(DM_ROMFS_SRC),$(DM_ROOT)/data/switch/3.3.94012/Update/RomFS)
GENH=dm_vault_tab.h dm_hud_exp.h dm_bright_levels.inc
NEED_ROMFS=@test -f "$(ROMFS)/data/build_manifest.psv" || { echo "🔴 没找到游戏文件：$(ROMFS)/data/build_manifest.psv。把 Switch 版 3.3.94012 的 Update/RomFS 放到这里，或用环境变量 DM_ROMFS_SRC 指过去（见 dm/README.md「从你的游戏文件生成资源」）"; exit 1; }
dm_vault_tab.h: ../tools/gen_vault_table.py
	$(NEED_ROMFS)
	python3 ../tools/gen_vault_table.py "$(ROMFS)" > $@.tmp && mv $@.tmp $@
dm_hud_exp.h: ../tools/gen_hud_exp.py ../tools/romfs_art.py ../tools/romfs_entry.py
	$(NEED_ROMFS)
	python3 ../tools/gen_hud_exp.py "$(ROMFS)" > $@.tmp && mv $@.tmp $@
dm_bright_levels.inc: ../tools/gen_bright_levels.py ../tools/touch_layout.py ../tools/romfs_entry.py
	$(NEED_ROMFS)
	python3 ../tools/gen_bright_levels.py "$(ROMFS)" > $@.tmp && mv $@.tmp $@
