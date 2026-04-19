# Todo5 服务端完成说明

## 修改文件

- server_oop/net/chat_server.cpp
- server_oop/repository/conversation_repository.h
- server_oop/repository/conversation_repository.cpp
- server_oop/repository/message_repository.h
- server_oop/repository/message_repository.cpp
- server_oop/repository/user_repository.cpp
- server_oop/service/conversation_service.h
- server_oop/service/conversation_service.cpp
- server_oop/service/message_service.h
- server_oop/service/message_service.cpp
- server_oop/src/main.cpp
- CMakeLists.txt

## 历史恢复主链路

- 登录后同步接口继续返回会话列表（由 ConversationRepository::fetchBootstrap 提供）。
- 客户端打开会话后可调用历史接口按会话拉取消息（MessageRepository::fetchHistory）。
- 历史消息读取完全来自数据库表，不依赖进程内缓存。
- 重新登录后可再次通过同步 + 历史请求恢复会话入口与消息内容。

## 历史消息字段（满足气泡 UI）

历史接口返回消息项包含：

- conversation_id（在 data 顶层）
- message_id
- sender_id
- sender_user_id（兼容别名）
- sender_account
- sender_nickname
- sender_avatar
- content
- ts

## 历史与实时字段对齐

- 实时事件中包含 sender_account/sender_nickname/sender_avatar/content/ts/message_id/conversation_id。
- 历史消息补齐 sender_account，并保留 sender_id/sender_user_id 双字段，降低客户端双轨适配成本。
- 未改变响应 envelope（{ok, code, message, data}）与事件 envelope（{event, data}）。

## 历史顺序与分页基础

- fetchHistory 使用 m.id DESC LIMIT N 拉取最新一批，再在返回前反转为时间正序展示。
- 支持 before_message_id 继续上翻更早消息，具备分页基础。
- 不会因重新登录导致顺序语义变化。

## 数据库存储确认

历史恢复依赖字段：

- messages.id
- messages.conversation_id
- messages.sender_user_id
- messages.content
- messages.created_at
- conversations.last_message_id
- conversation_members.unread_count
- conversation_members.last_read_message_id

当前 schema 已可满足“重新登录后查看历史聊天”能力。

## group_member_joined 持久化策略

- 当前仍未将 group_member_joined 持久化入库。
- 在线成员可收到实时 group_member_joined 事件用于即时渲染。
- 重新登录后不会回放未持久化的旧加入事件。

## 重新登录后可恢复/不可恢复边界

可恢复：

- 会话列表、最近消息预览、未读数
- 历史聊天消息

不可恢复（本轮设计内）：

- 过去未持久化的 group_member_joined 系统事件
