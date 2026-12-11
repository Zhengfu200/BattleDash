---
name: BattleDash 版本日志
description: 按周核对最新正式版并提交中文版本日志草稿。
on:
  schedule:
    - cron: '17 2 * * 1'
  workflow_dispatch:
permissions:
  contents: read
  pull-requests: read
  actions: read
engine:
  id: copilot
  model: claude-haiku-5.5
  fallback-models: [claude-haiku-4.5]
imports:
  - .github/agents/battledash-release-log.agent.md
tools:
  bash: false
  cli-proxy: false
  edit: true
  github:
    mode: local
    toolsets: [repos, pull_requests, actions]
    allowed-repos: [zhengfu200/battledash]
    min-integrity: none
    allowed:
      - get_latest_release
      - list_releases
      - get_tag
      - list_commits
      - get_commit
      - get_file_contents
      - list_pull_requests
      - get_pull_request
      - actions_get
      - actions_list
concurrency: release-log
timeout-minutes: 15
safe-outputs:
  create-pull-request:
    max: 1
    draft: true
    base-branch: main
    title-prefix: '[版本日志] '
    allowed-files: ['docs/release-log/v*.md']
    fallback-as-issue: false
  noop:
---

撰写本次运行时 GitHub 标记为 Latest 的正式版日志。

先检查 `main` 上是否已有该标签对应的日志，再检查是否有标题为 `[版本日志] <tag>` 的开放 PR。已有日志或开放 PR 时，使用 `noop` 记录原因并结束。无法核实正式发布标签时，也使用 `noop` 说明原因。

按版本日志 Agent 的要求补充证据和建议，仅新建当前版本对应的 Markdown 文件。使用 `create_pull_request` 提交草稿，传入的标题只写发布标签，前缀由工作流添加。PR 正文链接发布页，简要说明日志写到什么位置和哪些实机验证仍待开发者确认。
