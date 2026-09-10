/** @brief 固定周期的位置式 PID，独立于电机和 HAL。 */
#ifndef ALGORITHM_PID_H
#define ALGORITHM_PID_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    float kp, ki, kd;
    float max_out, max_iout; /**< 非负限幅。 */
    float set, feedback;
    float error, last_error;
    float pout, iout, dout, out;
} PID;

/**
 * @brief 设置 PID 参数并清零运行状态。
 * @param[out] pid 上层定义的 PID 对象地址，必须有效，不能为 NULL。
 * @param[in] kp 比例增益。
 * @param[in] ki 每个控制周期的积分增益，已包含周期影响。
 * @param[in] kd 每个控制周期的微分增益，已包含周期影响。
 * @param[in] max_out 总输出绝对值上限，非负；为零时输出恒为零。
 * @param[in] max_iout 积分输出绝对值上限，非负；为零时关闭积分输出。
 * @return 无返回值。
 * @note 所有数值参数必须有限；对象由上层持有，不动态分配。
 */
void PIDInit(PID *pid, float kp, float ki, float kd, float max_out, float max_iout);
/**
 * @brief 计算一次固定周期的位置式 PID，并更新对象中的运行状态。
 * @param[in,out] pid 已初始化的有效 PID 对象地址，不能为 NULL。
 * @param[in] feedback 当前反馈值，必须有限，与 set 使用同一单位。
 * @param[in] set 目标值，必须有限；误差按 set-feedback 计算。
 * @return 限制在 [-max_out, max_out] 内的输出，同时保存到 pid->out。
 * @note I+=ki*误差，D=kd*(误差-上次误差)。按调参时的固定周期调用。
 */
float PIDCalculate(PID *pid, float feedback, float set);
/**
 * @brief 清除目标、反馈、误差和各项输出，保留增益和限幅。
 * @param[in,out] pid 要清除状态的有效 PID 对象地址，不能为 NULL。
 * @return 无返回值。
 */
void PIDClear(PID *pid);

#ifdef __cplusplus
}
#endif
#endif
