# 安全策略

**简体中文** | [English](SECURITY.en.md)

## 支持版本

| 版本 | 支持 |
|------|------|
| 1.0.x | 是 |
| 更早版本 | 否 |

## 报告漏洞

请**不要**为安全敏感问题创建公开 issue。

优先使用：

1. GitHub Security Advisories：https://github.com/yanxijian/ShellExtContextMenuHandler/security/advisories/new
2. 通过 GitHub 个人页上的联系方式联系维护者：https://github.com/yanxijian

请包含：

- 受影响的版本或 commit
- 影响评估
- 尽量提供最小复现

我们目标在 7 天内确认收到报告。Shell 扩展运行在 Explorer 进程内，涉及注册表、配置加载或 `launch` 动作的问题请特别说明触发条件。

## 配置信任边界

DLL 同目录的 `menu.json` 和 `icons/` 是受信任配置：`launch` 菜单项会启动其中指定的可执行文件。安装目录必须只允许管理员写入（例如 `Program Files`），不要把扩展安装在普通用户可写的目录中。`registration.json` 只在注册/卸载时读取，同样应受管理员写权限保护。
