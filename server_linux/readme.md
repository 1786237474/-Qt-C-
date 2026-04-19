## 系统依赖
本项目依赖以下库，请确保已安装：

1. **MySQL 开发库**：
   - 包含头文件 `mysql/mysql.h` 和库文件 `libmysqlclient`。
   - 在 Debian/Ubuntu 系统上，可以通过以下命令安装：
     ```bash
     sudo apt-get install libmysqlclient-dev
     ```

2. **libsodium 加密库**：
   - 包含头文件 `sodium.h` 和库文件 `libsodium`。
   - 在 Debian/Ubuntu 系统上，可以通过以下命令安装：
     ```bash
     sudo apt-get install libsodium-dev
     ```