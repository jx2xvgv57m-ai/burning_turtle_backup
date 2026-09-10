#include "pid.h"

void PIDInit(PID *pid, float kp, float ki, float kd, float max_out, float max_iout)
{
    *pid = (PID){.kp = kp, .ki = ki, .kd = kd,
                 .max_out = max_out, .max_iout = max_iout};
}

float PIDCalculate(PID *pid, float feedback, float set)
{
    pid->last_error = pid->error;
    pid->set = set;
    pid->feedback = feedback;
    pid->error = set - feedback;
    pid->pout = pid->kp * pid->error;
    pid->iout += pid->ki * pid->error;
    if (pid->iout > pid->max_iout) pid->iout = pid->max_iout;
    else if (pid->iout < -pid->max_iout) pid->iout = -pid->max_iout;
    pid->dout = pid->kd * (pid->error - pid->last_error);
    pid->out = pid->pout + pid->iout + pid->dout;
    if (pid->out > pid->max_out) pid->out = pid->max_out;
    else if (pid->out < -pid->max_out) pid->out = -pid->max_out;
    return pid->out;
}

void PIDClear(PID *pid)
{
    pid->set = pid->feedback = 0.0f;
    pid->error = pid->last_error = 0.0f;
    pid->pout = pid->iout = pid->dout = pid->out = 0.0f;
}
