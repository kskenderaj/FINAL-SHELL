/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   pipeline.c                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: klejdi <klejdi@student.42.fr>              +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2025/11/18 00:00:00 by klejdi            #+#    #+#             */
/*   Updated: 2025/11/26 13:50:49 by klejdi           ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "main.h"

int handle_pipeline(t_cmd_list *cmdlst, t_env_list *env, t_shell_state *shell)
{
	char **envp;
	int ret;

	envp = env_list_to_array(env, shell);
	if (!envp)
		return (1);
	ret = exec_pipeline(cmdlst, envp, shell);
	return (ret);
}

int is_empty_command(t_cmd_node *cmd)
{
	if (!cmd->cmd || !cmd->cmd[0])
		return (1);
	if (cmd->cmd[0] && !cmd->cmd[0][0])
		return (1);
	return (0);
}