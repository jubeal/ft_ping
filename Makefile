NAME		= ft_ping

CC			= gcc
CFLAGS		= -Wall -Wextra -Werror -O3
DEPFLAGS	= -MMD -MP

SRC_DIR		= src
OBJ_DIR		= obj
INC_DIR		= includes

SRCS		= $(SRC_DIR)/main.c \
			  $(SRC_DIR)/ft_ping.c \
			  $(SRC_DIR)/icmp.c
OBJS		= $(SRCS:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
DEPS		= $(OBJS:.o=.d)

# Docker test environment (Debian 7, see Dockerfile)
IMAGE		= ft_ping-debian7
CONTAINER	= ft_ping
MOUNT_DIR	= /ft_ping

# Where `make` runs:
#  - inside the container (IN_DOCKER is set by the Dockerfile): build ft_ping;
#  - on the host with Docker: build the image, start the container and build
#    ft_ping inside it, so the binary is made by Debian 7's gcc and glibc;
#  - on a machine without Docker (e.g. the grading VM): build ft_ping directly.
ifdef IN_DOCKER
USE_DOCKER	=
else
USE_DOCKER	= $(shell command -v docker 2>/dev/null)
endif

# In the container, make runs as root: give the files it creates back to the
# owner of the project folder, so the host can still edit and delete them.
ifdef IN_DOCKER
FIX_OWNER	= chown $$(stat -c %u:%g $(CURDIR))
else
FIX_OWNER	= :
endif

# Colors
RESET		= \033[0m
BOLD		= \033[1m
RED			= \033[31m
GREEN		= \033[32m
YELLOW		= \033[33m
BLUE		= \033[34m
CYAN		= \033[36m

ifneq ($(USE_DOCKER),)
all: docker
else
all: $(NAME)
endif

$(NAME): $(OBJS)
	@printf "$(BLUE)$(BOLD)[LINK]$(RESET)    $(CYAN)%s$(RESET)\n" "$(NAME)"
	@$(CC) $(CFLAGS) $(OBJS) -lm -o $(NAME)
	@$(FIX_OWNER) $(NAME)
	@printf "$(GREEN)$(BOLD)✔ $(NAME) built successfully!$(RESET)\n"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	@$(FIX_OWNER) $(OBJ_DIR)
	@printf "$(YELLOW)$(BOLD)[CC]$(RESET)      %s $(BOLD)→$(RESET) %s\n" "$<" "$@"
	@$(CC) $(CFLAGS) $(DEPFLAGS) -I$(INC_DIR) -c $< -o $@
	@$(FIX_OWNER) $@ $(@:.o=.d)

clean:
	@printf "$(RED)$(BOLD)[CLEAN]$(RESET)   removing $(OBJ_DIR)/\n"
	@rm -rf $(OBJ_DIR)

fclean: clean
	@printf "$(RED)$(BOLD)[FCLEAN]$(RESET)  removing $(NAME)\n"
	@rm -f $(NAME)

re: fclean all

# ------------------------------------------------------------------ docker --

# Builds the image (cached after the first time), starts the container with
# the project folder mounted at $(MOUNT_DIR), then builds ft_ping in it.
docker: image container
	@docker exec $(CONTAINER) make --no-print-directory -C $(MOUNT_DIR)

image:
	@printf "$(BLUE)$(BOLD)[DOCKER]$(RESET)  building image $(CYAN)%s$(RESET)\n" "$(IMAGE)"
	@docker build -q -t $(IMAGE) . >/dev/null

# Starts the container if it isn't running: creates it, or restarts it.
container:
	@if [ -z "$$(docker ps -q -f name=^$(CONTAINER)$$)" ]; then \
		printf "$(BLUE)$(BOLD)[DOCKER]$(RESET)  starting container $(CYAN)%s$(RESET)\n" "$(CONTAINER)"; \
		docker start $(CONTAINER) >/dev/null 2>&1 || \
		docker run -d --name $(CONTAINER) --cap-add NET_RAW \
			-v "$(CURDIR)":$(MOUNT_DIR) $(IMAGE) >/dev/null; \
		sleep 1; \
		if [ -z "$$(docker ps -q -f name=^$(CONTAINER)$$)" ]; then \
			docker logs $(CONTAINER); exit 1; \
		fi; \
	fi

# Opens a shell in the container, in the project folder.
start: container
	@docker exec -it -w $(MOUNT_DIR) $(CONTAINER) bash

# Removes the container (the image stays, so the next `make` is fast).
stop:
	@printf "$(RED)$(BOLD)[DOCKER]$(RESET)  removing container $(CYAN)%s$(RESET)\n" "$(CONTAINER)"
	@docker rm -f $(CONTAINER) >/dev/null 2>&1 || true

-include $(DEPS)

.PHONY: all clean fclean re docker image container start stop
