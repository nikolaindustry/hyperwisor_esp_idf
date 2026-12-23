/**
 * @file hyperwisor_cmd.h
 * @brief JSON command parser and router (S3 port: no GPIO/OTA built-ins)
 */

#ifndef HYPERWISOR_CMD_H
#define HYPERWISOR_CMD_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "cJSON.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef CONFIG_HYPERWISOR_CMD_MAX_HANDLERS
#define HYPERWISOR_CMD_MAX_HANDLERS CONFIG_HYPERWISOR_CMD_MAX_HANDLERS
#else
#define HYPERWISOR_CMD_MAX_HANDLERS 16
#endif

esp_err_t hyperwisor_cmd_process(const char *json_str);
cJSON *hyperwisor_cmd_build_response(const char *from, cJSON *payload);
esp_err_t hyperwisor_cmd_register(const char *command,
                                   void (*handler)(const char *from, cJSON *payload));

/* Canonical outbound emitter. Builds and sends over the websocket:
 *   { "targetId": <target_id>,
 *     "payload": { "commands": [ { "command": <command>,
 *                                   "actions":  [ { "action": <action>,
 *                                                    "params": <params> } ] } ] } }
 * Takes ownership of `params` (may be NULL for an empty params object). */
esp_err_t hyperwisor_emit(const char *target_id,
                           const char *command,
                           const char *action,
                           cJSON *params);

/* Built-in SYSTEM handler (restart, uptime). Application may register this
 * explicitly via hyperwisor_register_cmd_handler("SYSTEM", hyperwisor_cmd_handle_system). */
void hyperwisor_cmd_handle_system(const char *from, cJSON *payload);

/* Built-in DEVICE_STATUS handler. Mirrors the Arduino hyperwisor-iot library:
 *   realtime.sendTo(from, { status: "online", response: "device_status" });
 * Produces the flat `{"targetId":from,"payload":{status,response}}` shape the
 * Android/dashboard clients expect (NOT the commands[]/actions[] wrapped one). */
void hyperwisor_cmd_handle_device_status(const char *from, cJSON *payload);

/* ---------------------------------------------------------------------------
 * Answering a command.
 *
 * This component answered nothing. A command arrived, the handler acted on it,
 * and the platform learned whether the frame had been delivered -- never
 * whether the machine did the thing. Survivable for a person, who can look at
 * the pump. Not survivable for a rule, and the single reason an AI cannot
 * operate this platform: an agent that cannot hear back is guessing about
 * hardware.
 *
 * Contract: Hyperwisor-v4/docs/signals-v1-spec.md section 4.
 *
 * Call one of these from inside a registered handler. If a handler calls none,
 * the component acknowledges on its behalf once the payload is processed, so
 * silence is impossible -- including from firmware that never thought about
 * replying. That automatic answer carries "auto": true rather than dressing
 * itself up as a confirmation: all it attests is that the device received the
 * command and did not object, which is a different fact from the device
 * reporting its state.
 *
 * The first answer wins; later calls for the same command are ignored.
 * A command that arrives without an id is answered with nothing at all, which
 * is what every already-deployed caller expects.
 * ------------------------------------------------------------------------- */

/** Done. */
void hyperwisor_reply_ok(void);

/** Done, and here is what the signals now read. Takes ownership of `state`,
 *  which must be a cJSON object; pass NULL for a bare ok.
 *
 *  Spec R4: the reply carries resulting state, so a caller can verify its own
 *  work rather than assume it. */
void hyperwisor_reply_ok_state(cJSON *state);

/** Refused. `reason` is shown to a person, so write it for one:
 *  "dry-run lock is set" beats "ERR_017". */
void hyperwisor_reply_error(const char *code, const char *reason);

/** Started, and it takes a while -- a tank fill, an OTA.
 *
 *  Not optional politeness. Without it a caller sees a timeout, assumes
 *  failure and retries, which on a pump means starting it twice.
 *  Pass eta_s = 0 if the duration is unknown. */
void hyperwisor_reply_accepted(const char *handle, uint32_t eta_s);

/** Whether the command in hand asked to be answered. False for a caller that
 *  set no id: there is nothing to correlate a reply with. */
bool hyperwisor_reply_expected(void);

/* JSON utility helpers for Arduino-style payload.commands[] / actions[] / params traversal */
cJSON *hyperwisor_cmd_find_command(cJSON *payload, const char *command_name);
cJSON *hyperwisor_cmd_find_action(cJSON *payload, const char *command_name, const char *action_name);
cJSON *hyperwisor_cmd_find_params(cJSON *payload, const char *command_name, const char *action_name);

#ifdef __cplusplus
}
#endif

#endif /* HYPERWISOR_CMD_H */
