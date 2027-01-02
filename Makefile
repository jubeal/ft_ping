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

# Colors
RESET		= \033[0m
BOLD		= \033[1m
RED			= \033[31m
GREEN		= \033[32m
YELLOW		= \033[33m
BLUE		= \033[34m
CYAN		= \033[36m

all: $(NAME)

$(NAME): $(OBJS)
	@printf "$(BLUE)$(BOLD)[LINK]$(RESET)    $(CYAN)%s$(RESET)\n" "$(NAME)"
	@$(CC) $(CFLAGS) $(OBJS) -lm -o $(NAME)
	@printf "$(GREEN)$(BOLD)✔ $(NAME) built successfully!$(RESET)\n"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	@printf "$(YELLOW)$(BOLD)[CC]$(RESET)      %s $(BOLD)→$(RESET) %s\n" "$<" "$@"
	@$(CC) $(CFLAGS) $(DEPFLAGS) -I$(INC_DIR) -c $< -o $@

clean:
	@printf "$(RED)$(BOLD)[CLEAN]$(RESET)   removing $(OBJ_DIR)/\n"
	@rm -rf $(OBJ_DIR)

fclean: clean
	@printf "$(RED)$(BOLD)[FCLEAN]$(RESET)  removing $(NAME)\n"
	@rm -f $(NAME)

re: fclean all

-include $(DEPS)

.PHONY: all clean fclean re
