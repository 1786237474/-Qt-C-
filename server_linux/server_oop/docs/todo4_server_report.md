# Todo4 服务端完成说明

## 改动文件

- server_oop/repository/conversation_repository.h
- server_oop/repository/conversation_repository.cpp
- server_oop/repository/message_repository.h
- server_oop/repository/message_repository.cpp
- server_oop/repository/user_repository.cpp
- server_oop/service/conversation_service.h
- server_oop/service/conversation_service.cpp
- server_oop/service/message_service.h
- server_oop/service/message_service.cpp
- server_oop/net/chat_server.cpp
- server_oop/src/main.cpp
- CMakeLists.txt

## 历史恢复依赖的数据库字段

历史消息恢复完全基于数据库，不依赖进程内缓存，核心字段如下：

- messages.id
- messages.conversation_id
- messages.sender_user_id
- messages.content
- messages.created_at
- conversations.last_message_id
- conversation_members.unread_count
- conversation_members.last_read_message_id

## 新增的群成员加入事件

已新增并推送事件：group_member_joined（event/data 结构不变）。

推送时机：

- 建群成功后（对本次新增成员）
- 邀请成员成功后

事件数据包含：

- conversation_id
- added_members（每项含 user_id/account/nickname/avatar）
- added_user_ids
- event_ts

## 事件是否持久化

本轮未将 group_member_joined 作为系统消息入库持久化。

结论：

- 在线用户可实时收到该事件并渲染“xxx 加入群聊”
- 重新登录后不会回放过去的加入事件
- 历史接口仍以聊天消息为主

## 客户端新 UI 所需字段确认

### 历史消息（已提供）

- message_id
- sender_id
- sender_user_id（兼容别名）
- sender_nickname
- sender_avatar
- content
- ts

### 实时消息事件（已提供）

- conversation_id
- message_id
- sender_account
- sender_nickname
- sender_avatar
- content
- ts
- sender_user_id
- sender_id（兼容别名）
