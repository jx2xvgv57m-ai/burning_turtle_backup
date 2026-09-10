#include "Referee.h"
#include "CRC8_CRC16.h"
#include <string.h>

#define REFEREE_ASSERT_DATA_SIZE(type, length) \
    _Static_assert(sizeof(type) == (length), #type " size does not match referee protocol")

REFEREE_ASSERT_DATA_SIZE(ext_game_state_t, Referee_LEN_game_state);
REFEREE_ASSERT_DATA_SIZE(ext_game_result_t, Referee_LEN_game_result);
REFEREE_ASSERT_DATA_SIZE(ext_game_robot_HP_t, Referee_LEN_game_robot_HP);
REFEREE_ASSERT_DATA_SIZE(ext_event_data_t, Referee_LEN_event_data);
REFEREE_ASSERT_DATA_SIZE(ext_referee_warning_t, Referee_LEN_supply_warm);
REFEREE_ASSERT_DATA_SIZE(ext_dart_remaining_time_t, Referee_LEN_dart_info);
REFEREE_ASSERT_DATA_SIZE(ext_robot_status_t, Referee_LEN_game_robot_state);
REFEREE_ASSERT_DATA_SIZE(ext_power_heat_data_t, Referee_LEN_power_heat_data);
REFEREE_ASSERT_DATA_SIZE(ext_robot_pos_t, Referee_LEN_game_robot_pos);
REFEREE_ASSERT_DATA_SIZE(ext_buff_t, Referee_LEN_buff_musk);
REFEREE_ASSERT_DATA_SIZE(ext_robot_hurt_t, Referee_LEN_robot_hurt);
REFEREE_ASSERT_DATA_SIZE(ext_shoot_data_t, Referee_LEN_shoot_data);
REFEREE_ASSERT_DATA_SIZE(ext_bullet_remaining_t, Referee_LEN_bullet_remaining);
REFEREE_ASSERT_DATA_SIZE(ext_rfid_status_t, Referee_LEN_rfid_status);
REFEREE_ASSERT_DATA_SIZE(ext_dart_client_cmd_t, Referee_LEN_dart_client_directive);
REFEREE_ASSERT_DATA_SIZE(ext_ground_robot_position_t, Referee_LEN_dart_all_robot_position);
REFEREE_ASSERT_DATA_SIZE(ext_radar_mark_data_t, Referee_LEN_radar_mark);
REFEREE_ASSERT_DATA_SIZE(ext_sentry_info_t, Referee_LEN_entry_info);
REFEREE_ASSERT_DATA_SIZE(ext_radar_info_t, Referee_LEN_radar_info);
REFEREE_ASSERT_DATA_SIZE(ext_student_interactive_header_data_t,
                         Referee_LEN_robot_interactive_header_data);
REFEREE_ASSERT_DATA_SIZE(ext_custom_robot_data_t,
                         Referee_LEN_controller_interactive_header_data);
REFEREE_ASSERT_DATA_SIZE(ext_map_command_t, Referee_LEN_map_command);
REFEREE_ASSERT_DATA_SIZE(ext_map_robot_data_t, Referee_LEN_robot_map_robot_data);
REFEREE_ASSERT_DATA_SIZE(ext_custom_client_data_t, Referee_LEN_robot_custom_client);
REFEREE_ASSERT_DATA_SIZE(ext_map_data_t, Referee_LEN_robot_entry_info_receive);
REFEREE_ASSERT_DATA_SIZE(ext_custom_info_t, Referee_LEN_robot_custom_info_receive);
REFEREE_ASSERT_DATA_SIZE(ext_robot_custom_data_t, Referee_LEN_robot_custom);
REFEREE_ASSERT_DATA_SIZE(ext_robot_custom_data_2_t, Referee_LEN_robot_custom_data_2);
REFEREE_ASSERT_DATA_SIZE(ext_robot_custom_data_3_t, Referee_LEN_robot_custom_data_3);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_position_t, Referee_LEN_radar_opponent_position);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_health_t, Referee_LEN_radar_opponent_health);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_ammo_t, Referee_LEN_radar_opponent_ammo);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_team_status_t,
                         Referee_LEN_radar_opponent_team_status);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_buffs_t, Referee_LEN_radar_opponent_buffs);
REFEREE_ASSERT_DATA_SIZE(ext_radar_opponent_jamming_key_t,
                         Referee_LEN_radar_opponent_jamming_key);


_Static_assert(sizeof(frame_header_struct_t) == 5, "frame header size");
Referee_info_t Referee;
uint8_t Referee_ID, Referee_Hit_Flag, bit_2;
static uint8_t rx_data[REFEREE_RX_FRAME_MAX_SIZE];
static uint16_t rx_length;
static ModuleIndex device;
static UART_Port uart_port;
static uint8_t registered;

UART_Status RefereeRegister(ModuleIndex index, UART_Port port, uint32_t baudrate)
{
    if (registered) return UART_STATUS_ALREADY_REGISTERED;
    UART_Status status = UARTRegister(index, port, baudrate, RefereeReceive);
    if (status != UART_STATUS_OK) return status;
    device = index;
    uart_port = port;
    registered = 1;
    return UART_STATUS_OK;
}

UART_Status RefereeInit(void)
{
    if (!registered) return UART_STATUS_NOT_REGISTERED;
    return UARTInit(uart_port);
}

static void JudgeTeam(void)
{
    uint16_t id = Referee.GameRobotStat.robot_id;
    memset(&Referee.ids, 0, sizeof(Referee.ids));
    Referee.SelfClient = 0;
    if (!((id >= 1 && id <= 11) || (id >= 101 && id <= 111))) return;
    uint16_t base = id >= 101 ? 100 : 0;
    Referee.ids.teammate_hero = base + 1;
    Referee.ids.teammate_engineer = base + 2;
    Referee.ids.teammate_infantry3 = base + 3;
    Referee.ids.teammate_infantry4 = base + 4;
    Referee.ids.teammate_infantry5 = base + 5;
    Referee.ids.teammate_plane = base + 6;
    Referee.ids.teammate_sentry = base + 7;
    Referee.ids.teammate_dart = base + 8;
    Referee.ids.teammate_radar = base + 9;
    Referee.ids.teammate_outpost = base + 10;
    Referee.ids.teammate_base = base + 11;
    Referee.ids.client_hero = 0x0100 + base + 1;
    Referee.ids.client_engineer = 0x0100 + base + 2;
    Referee.ids.client_infantry3 = 0x0100 + base + 3;
    Referee.ids.client_infantry4 = 0x0100 + base + 4;
    Referee.ids.client_infantry5 = 0x0100 + base + 5;
    Referee.ids.client_plane = 0x0100 + base + 6;
    if (id - base <= 6) Referee.SelfClient = 0x0100 + id;
}

/* Only publish a known payload after both CRCs and its length have passed. */
static void Decode(uint8_t *frame, uint16_t length)
{
    uint16_t cmd = (uint16_t)(frame[5] | ((uint16_t)frame[6] << 8));
    void *destination;
    uint16_t size;
    switch (cmd)
    {
    case Referee_ID_robot_hurt: destination = &Referee.RobotHurt; size = Referee_LEN_robot_hurt; break;
    case Referee_ID_robot_custom_info_receive: destination = &Referee.SendData; size = Referee_LEN_robot_custom_info_receive; break;
    case Referee_ID_game_state: destination = &Referee.GameState; size = Referee_LEN_game_state; break;
    case Referee_ID_game_result: destination = &Referee.GameResult; size = Referee_LEN_game_result; break;
    case Referee_ID_game_robot_HP: destination = &Referee.GameRobotHP; size = Referee_LEN_game_robot_HP; break;
    case Referee_ID_event_data: destination = &Referee.EventData; size = Referee_LEN_event_data; break;
    case Referee_ID_supply_warm: destination = &Referee.RefereeWarning; size = Referee_LEN_supply_warm; break;
    case Referee_ID_dart_info: destination = &Referee.DartRemainingTime; size = Referee_LEN_dart_info; break;
    case Referee_ID_game_robot_state: destination = &Referee.GameRobotStat; size = Referee_LEN_game_robot_state; break;
    case Referee_ID_power_heat_data: destination = &Referee.PowerHeatData; size = Referee_LEN_power_heat_data; break;
    case Referee_ID_game_robot_pos: destination = &Referee.GameRobotPos; size = Referee_LEN_game_robot_pos; break;
    case Referee_ID_buff_musk: destination = &Referee.Buff; size = Referee_LEN_buff_musk; break;
    case Referee_ID_shoot_data: destination = &Referee.ShootData; size = Referee_LEN_shoot_data; break;
    case Referee_ID_bullet_remaining: destination = &Referee.BulletRemaining; size = Referee_LEN_bullet_remaining; break;
    case Referee_ID_rfid_status: destination = &Referee.RfidStatus; size = Referee_LEN_rfid_status; break;
    case Referee_ID_dart_client_directive: destination = &Referee.DartClient; size = Referee_LEN_dart_client_directive; break;
    case Referee_ID_dart_all_robot_position: destination = &Referee.RobotPosition; size = Referee_LEN_dart_all_robot_position; break;
    case Referee_ID_radar_mark: destination = &Referee.RadarMark; size = Referee_LEN_radar_mark; break;
    case Referee_ID_entry_info: destination = &Referee.SentryInfo; size = Referee_LEN_entry_info; break;
    case Referee_ID_radar_info: destination = &Referee.RadarInfo; size = Referee_LEN_radar_info; break;
    case Referee_ID_controller_interactive_header_data: destination = &Referee.robot_custom_data; size = Referee_LEN_controller_interactive_header_data; break;
    case Referee_ID_map_command: destination = &Referee.MapCommand; size = Referee_LEN_map_command; break;
    case Referee_ID_robot_map_robot_data: destination = &Referee.EnemyPosition; size = Referee_LEN_robot_map_robot_data; break;
    case Referee_ID_robot_custom_client: destination = &Referee.Custom; size = Referee_LEN_robot_custom_client; break;
    case Referee_ID_robot_custom: destination = &Referee.Robot_Custom_Data; size = Referee_LEN_robot_custom; break;
    case Referee_ID_robot_custom_data_2: destination = &Referee.Robot_Custom_Data_2; size = Referee_LEN_robot_custom_data_2; break;
    case Referee_ID_robot_custom_data_3: destination = &Referee.Robot_Custom_Data_3; size = Referee_LEN_robot_custom_data_3; break;
    case Referee_ID_radar_opponent_position: destination = &Referee.RadarOpponentPosition; size = Referee_LEN_radar_opponent_position; break;
    case Referee_ID_radar_opponent_health: destination = &Referee.RadarOpponentHealth; size = Referee_LEN_radar_opponent_health; break;
    case Referee_ID_radar_opponent_ammo: destination = &Referee.RadarOpponentAmmo; size = Referee_LEN_radar_opponent_ammo; break;
    case Referee_ID_radar_opponent_team_status: destination = &Referee.RadarOpponentTeamStatus; size = Referee_LEN_radar_opponent_team_status; break;
    case Referee_ID_radar_opponent_buffs: destination = &Referee.RadarOpponentBuffs; size = Referee_LEN_radar_opponent_buffs; break;
    case Referee_ID_radar_opponent_jamming_key: destination = &Referee.RadarOpponentJammingKey; size = Referee_LEN_radar_opponent_jamming_key; break;
    case Referee_ID_robot_interactive_header_data:
        if (length < 6 || length > 118) return;
        memcpy(&Referee.StudentInteractive, frame + DATA, 6);
        memset(&Referee.StudentInteractiveData, 0, sizeof(Referee.StudentInteractiveData));
        memcpy(&Referee.StudentInteractiveData, frame + DATA + 6, length - 6);
        Referee.StudentInteractiveDataLength = (uint8_t)(length - 6);
        memcpy(&Referee.FrameHeader, frame, LEN_HEADER);
        return;
    case Referee_ID_robot_entry_info_receive:
        if (length != 103 && length != 105) return;
        memset(&Referee.SentryMapData, 0, sizeof(Referee.SentryMapData));
        memcpy(&Referee.SentryMapData, frame + DATA, length);
        memcpy(&Referee.FrameHeader, frame, LEN_HEADER);
        return;
    default: return;
    }
    // Preserve the supplied field-table variants; do not guess other versions.
    if (length != size && !(cmd == Referee_ID_game_robot_pos && length == 16) &&
        !(cmd == Referee_ID_map_command && length == 15)) return;
    memcpy(destination, frame + DATA, size);
    memcpy(&Referee.FrameHeader, frame, LEN_HEADER);
    if (cmd == Referee_ID_game_robot_state) JudgeTeam();
    if (cmd == Referee_ID_buff_musk) bit_2 = !(Referee.Buff.remaining_energy & 4);
    if (cmd == Referee_ID_robot_hurt && Referee.RobotHurt.hurt_type == 0)
    {
        Referee_ID = Referee.RobotHurt.armor_id;
        Referee_Hit_Flag = 1;
    }
}

void RefereeReceive(UART_RxFrame frame)
{
    if (!registered || frame.index != device || frame.port != uart_port ||
        frame.length > BSP_UART_MAX_DATA_SIZE) return;
    for (uint16_t i = 0; i < frame.length; ++i)
    {
        rx_data[rx_length++] = frame.data[i];
        while (rx_length)
        {
            uint16_t consumed = 1;
            if (rx_data[0] == REFREE_HEADER_SOF)
            {
                if (rx_length < LEN_HEADER) break;
                if (verify_CRC8_check_sum(rx_data, LEN_HEADER))
                {
                    uint16_t payload = (uint16_t)(rx_data[1] | ((uint16_t)rx_data[2] << 8));
                    if (payload <= REFEREE_RX_FRAME_MAX_SIZE - 9)
                    {
                        uint16_t total = payload + 9;
                        if (rx_length < total) break;
                        if (verify_CRC16_check_sum(rx_data, total))
                        {
                            Decode(rx_data, payload);
                            consumed = total;
                        }
                    }
                }
            }
            // CRC/length failures slide one byte, retaining a possible next SOF.
            rx_length -= consumed;
            memmove(rx_data, rx_data + consumed, rx_length);
        }
    }
}
