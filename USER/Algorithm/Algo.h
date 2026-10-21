#define VAL_LIMIT(val, min, max) \
  (((val) <= (min)) ? (min) : (((val) >= (max)) ? (max) : (val)))

#define fp32 float

#ifndef ABS
#define ABS(x) ( (x)>0?(x):-(x) )
#endif


#ifndef SIGN
#define SIGN(x) (((x) > 0) - ((x) < 0))
#endif