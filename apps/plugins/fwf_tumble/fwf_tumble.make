#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
# Fox's Woodland Friends arcade plugin: tumble.

FWF_TUMBLE_SRCDIR := $(APPSDIR)/plugins/fwf_tumble
FWF_TUMBLE_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_tumble
FWF_TUMBLE_SRC := $(call preprocess, $(FWF_TUMBLE_SRCDIR)/SOURCES)
FWF_TUMBLE_OBJ := $(call c2obj, $(FWF_TUMBLE_SRC))
OTHER_SRC += $(FWF_TUMBLE_SRC)
OTHER_INC += -I$(FWF_TUMBLE_SRCDIR)
ROCKS += $(FWF_TUMBLE_BUILDDIR)/fwf_tumble.rock
$(FWF_TUMBLE_BUILDDIR)/fwf_tumble.rock: $(FWF_TUMBLE_OBJ)
