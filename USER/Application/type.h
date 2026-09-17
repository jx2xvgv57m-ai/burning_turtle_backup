//
// Created by 51791 on 2026/9/15.
//

#ifndef BURNING_TURTLE_TYPE_H
#define BURNING_TURTLE_TYPE_H

//#define SINGLE_BOARD


#if !defined(SINGLE_BOARD) && !defined(DOUBLE_BOARD)
#define DOUBLE_BOARD
#endif
#if defined(SINGLE_BOARD) == defined(DOUBLE_BOARD)
#error "Select exactly one board type in CMake: SINGLE_BOARD or DOUBLE_BOARD"
#endif


#if defined(DOUBLE_BOARD)
//#define GIMBAL_BOARD
#if !defined(GIMBAL_BOARD) && !defined(CHASSIS_BOARD)
#define CHASSIS_BOARD
#endif
#if defined(GIMBAL_BOARD) == defined(CHASSIS_BOARD)
#error "Select exactly one: GIMBAL_BOARD or CHASSIS_BOARD"
#endif
#elif defined(GIMBAL_BOARD) || defined(CHASSIS_BOARD)
#error "GIMBAL_BOARD and CHASSIS_BOARD require DOUBLE_BOARD"
#endif


#endif //BURNING_TURTLE_TYPE_H
