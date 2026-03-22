# 关闭内核 Spectre v2 防御（仅用于测试/开发）

## ⚠️ 警告

**仅在测试/开发环境中使用！** 关闭 Spectre v2 防御会降低系统安全性，不应用于生产环境。

## 方法 1：内核启动参数（推荐，无需重新编译内核）

在内核启动参数中添加：

```bash
spectre_v2=off
```

### 对于 QEMU：

在启动 QEMU 时添加内核参数：

```bash
qemu-system-x86_64 \
  ... \
  -append "spectre_v2=off ..." \
  ...
```

### 对于 GRUB：

编辑 `/etc/default/grub`，在 `GRUB_CMDLINE_LINUX` 中添加：

```bash
GRUB_CMDLINE_LINUX="spectre_v2=off ..."
```

然后更新 GRUB 配置：

```bash
sudo update-grub
sudo reboot
```

## 方法 2：内核配置（需要重新编译内核）

在内核配置中禁用：

```bash
cd /path/to/linux-6.17
make menuconfig  # 或 make nconfig
```

导航到：
```
Processor type and features
  -> Mitigations for speculative execution vulnerabilities
    -> [ ] Spectre variant 2 mitigation (Spectre v2)
```

取消选中该选项，然后重新编译内核。

## 方法 3：运行时禁用（临时，重启后失效）

```bash
# 查看当前状态
cat /sys/devices/system/cpu/vulnerabilities/spectre_v2

# 禁用（需要 root）
echo 0 | sudo tee /sys/kernel/debug/x86/retp_enabled
```

注意：此方法可能不适用于所有内核版本。

## 验证

禁用后，检查是否生效：

```bash
# 查看 Spectre v2 状态
cat /proc/sys/kernel/spectre_v2

# 应该显示 "Vulnerable" 或 "Not affected"
```

## 推荐方案

**优先使用方案 1（内核启动参数）**，因为：
- 无需重新编译内核
- 可以快速切换
- 不影响其他系统

如果方案 1 不起作用，再考虑方案 2（重新编译内核）。

