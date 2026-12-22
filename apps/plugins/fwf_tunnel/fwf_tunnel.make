#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFTUNNEL_SRCDIR := $(APPSDIR)/plugins/fwf_tunnel
FWFTUNNEL_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_tunnel
FWFTUNNEL_SRC := $(call preprocess, $(FWFTUNNEL_SRCDIR)/SOURCES)
FWFTUNNEL_OBJ := $(call c2obj, $(FWFTUNNEL_SRC))
OTHER_SRC += $(FWFTUNNEL_SRC)
OTHER_INC += -I$(FWFTUNNEL_SRCDIR)
ROCKS += $(FWFTUNNEL_BUILDDIR)/fwf_tunnel.rock
$(FWFTUNNEL_BUILDDIR)/fwf_tunnel.rock: $(FWFTUNNEL_OBJ)
