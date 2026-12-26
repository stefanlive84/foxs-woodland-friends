# Fox's Woodland Friends: libmain (pet game + Tools + SDL host) and one lib per arcade game.
LOCAL_PATH := $(call my-dir)
APPS := $(LOCAL_PATH)/../../../../../apps
SHIM := $(LOCAL_PATH)/../../../../shim
GAME_CFLAGS := -O2 -w -fno-strict-aliasing -Wl,-Bsymbolic

include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../SDL/include $(SHIM) $(APPS)/plugins/woodland $(APPS)
LOCAL_CFLAGS := $(GAME_CFLAGS)
LOCAL_SRC_FILES := $(SHIM)/host.c \
  $(addprefix $(APPS)/plugins/woodland/,main.c pet.c gfx.c minigame.c music.c arcade.c art.c tools_stub.c) \
  $(wildcard $(APPS)/woodland_tools/*.c)
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_LDLIBS := -lGLESv1_CM -lGLESv2 -lOpenSLES -llog -landroid -lm
include $(BUILD_SHARED_LIBRARY)

define fwf_game
include $(CLEAR_VARS)
LOCAL_MODULE := $(1)
LOCAL_C_INCLUDES := $(SHIM) $(APPS)/plugins/$(1)
LOCAL_CFLAGS := $(GAME_CFLAGS)
LOCAL_LDFLAGS := -Wl,-Bsymbolic
LOCAL_SRC_FILES := $(SHIM)/game_glue.c $(addprefix $(APPS)/plugins/$(1)/,$(2))
include $(BUILD_SHARED_LIBRARY)
endef
$(eval $(call fwf_game,fwf_breaker,fwf_breaker.c))
$(eval $(call fwf_game,fwf_burrow,fwf_burrow.c))
$(eval $(call fwf_game,fwf_caterpillar,fwf_caterpillar.c))
$(eval $(call fwf_game,fwf_dandelion,fwf_dandelion.c))
$(eval $(call fwf_game,fwf_firefly,fwf_firefly.c))
$(eval $(call fwf_game,fwf_isle,fwf_isle.c))
$(eval $(call fwf_game,fwf_pondhop,fwf_pondhop.c))
$(eval $(call fwf_game,fwf_studio,studio.c))
$(eval $(call fwf_game,fwf_stumphop,fwf_stumphop.c))
$(eval $(call fwf_game,fwf_tumble,tumble.c))
$(eval $(call fwf_game,fwf_tunnel,fwf_tunnel.c))
