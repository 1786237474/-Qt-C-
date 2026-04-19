# Server Protocol Contract

## Conversation Summary (MSG_SYNC_RESP.data.conversations[])

Each item always includes:
- conversation_id: uint64
- type: int (1 = direct, 2 = group)
- title: string
- avatar: string
- peer_account: string (direct chat peer account; empty for group)
- last_message_id: uint64
- last_sender: string
- last_content: string (content only, never prefixed by sender)
- preview_text: string
- last_ts: uint64 (the only field for sorting and time display)
- unread: uint32

Rules:
- Direct chat preview: preview_text = last_content
- Group chat preview: preview_text = last_sender + "：" + last_content
- For group chat, if last sender nickname is missing while last_message_id != 0, last_sender fallback is "未知用户".

## Chat Event (MSG_CHAT_EVENT)

Message event payload includes:
- kind: "direct" | "group"
- conversation_id
- message_id
- sender_user_id
- sender_account
- sender_nickname
- sender_avatar
- content
- preview_text
- ts

## Unread Event (MSG_UNREAD_EVENT)

Current mode is incremental event, not full snapshot.

Event name: conversation_unread_changed
Data fields:
- mode: "incremental"
- conversation_id
- unread

## Group Create Response (MSG_GROUP_CREATE_RESP)

Response data includes:
- conversation_id
- group_name
- added_accounts
- added_user_ids

## Group Invite Response (MSG_GROUP_INVITE_RESP)

Response data includes:
- conversation_id
- added_accounts
- added_user_ids

## Read Cursor and Unread Source of Truth

Server-side source of truth:
- conversation_members.unread_count
- conversation_members.last_read_message_id

Read flow:
- MSG_MARK_READ_REQ updates unread_count to 0 and moves last_read_message_id to conversation last_message_id.
