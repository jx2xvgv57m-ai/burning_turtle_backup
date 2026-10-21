//
// Created by laiyo on 24-12-17.
//

#include "Feedforward_PID.h"
#include "math.h"

void VSP_PID_Init(VSP_PID_t *VSP, const fp32 parameters[PARAMS], fp32 k0, fp32 k1, fp32 k2, fp32 min_kp) {
    VSP->parameters[KP] = parameters[KP];
    VSP->parameters[KI] = parameters[KI];
    VSP->parameters[KD] = parameters[KD];
    VSP->parameters[MAX_INTEGRAL] = parameters[MAX_INTEGRAL];
    VSP->parameters[MAX_OUTPUT] = parameters[MAX_OUTPUT];

    VSP->error[CURR] = 0.0f;
    VSP->error[PREV] = 0.0f;
    VSP->reference = 0.0f;
    VSP->particle_p = 0.0f;
    VSP->particle_i = 0.0f;
    VSP->particle_d = 0.0f;
    VSP->output = 0.0f;

    VSP->k[0] = k0;
    VSP->k[1] = k1;
    VSP->k[2] = k2;
    VSP->minimum_kp = min_kp;
}

fp32 VSP_PID_Calc(VSP_PID_t *VSP, fp32 feedback, fp32 reference) {
        VSP->reference = reference;
        VSP->error[PREV] = VSP->error[CURR];
        VSP->error[CURR] = reference - feedback;

        // 计算当前的比例因子
        VSP->parameters[KP] = VSP->k[0] * log10f(VSP->k[1] * fabsf(VSP->error[CURR])) + VSP->k[2];
        // 对比例因子限幅
        if(VSP->parameters[KP] < VSP->minimum_kp) {
            VSP->parameters[KP] = VSP->minimum_kp;
        }

        VSP->particle_p = VSP->parameters[KP] * VSP->error[CURR];
        VSP->particle_i += VSP->parameters[KI] * (VSP->error[PREV] + VSP->error[CURR]);
        VSP->particle_d = VSP->parameters[KD] * (VSP->error[CURR] - VSP->error[PREV]);

        FABS_LIMIT(VSP->particle_i, VSP->parameters[MAX_INTEGRAL]);
        VSP->output = VSP->particle_p + VSP->particle_i + VSP->particle_d;
        FABS_LIMIT(VSP->output, VSP->parameters[MAX_OUTPUT]);

        return VSP->output;
}
