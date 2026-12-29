set pagination off
set confirm off
set print elements 4
set print frame-arguments none
set breakpoint pending on
break CNativeGeometryBackend3D_tests.cpp:2456
run
disable 1
catch throw
commands
  silent
  bt 10
  up 2
  info locals
  continue
end
continue
