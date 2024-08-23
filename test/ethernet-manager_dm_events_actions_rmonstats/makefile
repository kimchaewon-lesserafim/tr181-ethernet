include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o))) 

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP = amxm_execute_function \
			mod_ctrl_get

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))
include ../test_targets.mk
