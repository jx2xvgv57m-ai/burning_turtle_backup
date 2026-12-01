#define VAL_LIMIT(val, min, max) \
  (((val) <= (min)) ? (min) : (((val) >= (max)) ? (max) : (val)))

#define fp32 float

#ifndef ABS
#define ABS(x) ( (x)>0?(x):-(x) )
#endif


#ifndef SIGN
#define SIGN(x) (((x) > 0) - ((x) < 0))
#endif

/**
 * @brief 对变量进行对称限幅，限制在 [-limit, limit] 范围内
 * @param[in,out] x     待限幅的可修改变量，直接传变量，无需取地址
 * @param[in] limit     限幅值，必须为非负数
 * @note 参数可能被多次求值，不要传入带自增、自减等副作用的表达式。
 */
#define FABS_LIMIT(x, limit)           \
    do {                              \
        if ((x) > (limit)) {          \
            (x) = (limit);            \
        } else if ((x) < -(limit)) {  \
            (x) = -(limit);           \
        }                             \
    } while (0)

//定义 角度(度)转换到 弧度的比例
#ifndef ANGLE_TO_RAD
#define ANGLE_TO_RAD 0.01745329251994329576923690768489f
#endif

//定义 弧度转换到 角度(度)的比例
#ifndef RAD_TO_ANGLE
#define RAD_TO_ANGLE 57.295779513082320876798154814105f
#endif

//死区归零：支持有符号整数和浮点数；threshold为非负数，参数不要带自增等副作用
#define DEAD_ZONE_ZERO(value, threshold)        \
    do {                                        \
        if ((value) >= -(threshold) && (value) <= (threshold)) { \
            (value) = 0;                        \
        }                                       \
    } while (0)                                 
