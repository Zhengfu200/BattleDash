# BattleDash 版本日志

每个 GitHub 正式版对应一份 `v*.md`。日志记录相对上一正式版的更新、验证与待验收项，以及最多三条有依据的改进建议。[项目交接日志](../PROJECT-LOG.md)继续记录开发过程和开发者确认的实机结果。

## 启用与首次核对

1. 使用具有 Copilot 推理权限的 GitHub 帐户创建细粒度个人访问令牌，将帐户权限 **Copilot Requests** 设为 **Read**。把令牌存为本仓库的 Actions Secret `COPILOT_GITHUB_TOKEN`。 [GitHub 认证说明](https://github.github.com/gh-aw/setup/quick-start/#configuring-authentication) · [新建仓库 Secret](https://github.com/Zhengfu200/BattleDash/settings/secrets/actions/new)
2. 在 **Settings → Actions → General → Workflow permissions** 勾选 **Allow GitHub Actions to create and approve pull requests**，让工作流可用仓库令牌创建草稿 PR。保留默认的只读工作流权限。 [仓库设置](https://github.com/Zhengfu200/BattleDash/settings/actions)
3. 配置进入 `main` 后，在 **Actions → BattleDash 版本日志 → Run workflow** 手动运行一次，检查本次运行结果及日志 PR。之后工作流每周一北京时间 10:17 检查 GitHub Latest 正式版。已有该版本的日志或开放 PR 时会跳过。

可在仓库的 **Agents** 页面手动选用「BattleDash 版本日志」Agent。[定时工作流](../../.github/workflows/release-log.yml) 通过 Copilot CLI 生成日志，再由独立作业提交草稿。比较发布、收集证据和提交日志的逻辑见 [版本日志脚本](../../.github/scripts/release-log.mjs)。
