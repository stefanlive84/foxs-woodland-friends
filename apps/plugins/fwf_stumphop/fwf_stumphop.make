#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFSTUMPHOP_SRCDIR := $(APPSDIR)/plugins/fwf_stumphop
FWFSTUMPHOP_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_stumphop
FWFSTUMPHOP_SRC := $(call preprocess, $(FWFSTUMPHOP_SRCDIR)/SOURCES)
FWFSTUMPHOP_OBJ := $(call c2obj, $(FWFSTUMPHOP_SRC))
OTHER_SRC += $(FWFSTUMPHOP_SRC)
OTHER_INC += -I$(FWFSTUMPHOP_SRCDIR)
ROCKS += $(FWFSTUMPHOP_BUILDDIR)/fwf_stumphop.rock
$(FWFSTUMPHOP_BUILDDIR)/fwf_stumphop.rock: $(FWFSTUMPHOP_OBJ)
