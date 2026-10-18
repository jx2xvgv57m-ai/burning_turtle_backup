#define VAL_LIMIT(val, min, max) \
  (((val) <= (min)) ? (min) : (((val) >= (max)) ? (max) : (val)))
