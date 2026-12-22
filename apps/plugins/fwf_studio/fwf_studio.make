#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
# Fox's Woodland Friends arcade plugin: studio.

FWF_STUDIO_SRCDIR := $(APPSDIR)/plugins/fwf_studio
FWF_STUDIO_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_studio
FWF_STUDIO_SRC := $(call preprocess, $(FWF_STUDIO_SRCDIR)/SOURCES)
FWF_STUDIO_OBJ := $(call c2obj, $(FWF_STUDIO_SRC))
OTHER_SRC += $(FWF_STUDIO_SRC)
OTHER_INC += -I$(FWF_STUDIO_SRCDIR)
ROCKS += $(FWF_STUDIO_BUILDDIR)/fwf_studio.rock
$(FWF_STUDIO_BUILDDIR)/fwf_studio.rock: $(FWF_STUDIO_OBJ)
