//
// Created by 51791 on 2026/9/15.
//

#ifndef BURNING_TURTLE_TYPE_H
#define BURNING_TURTLE_TYPE_H

/* 板型宏由 CMake 的 BOARD_TYPE 选项传入。 */
#if defined(SINGLE_BOARD) == defined(DOUBLE_BOARD)
#error "Select exactly one board type in CMake: SINGLE_BOARD or DOUBLE_BOARD"
#endif



#endif //BURNING_TURTLE_TYPE_H
