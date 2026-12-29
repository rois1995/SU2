set pagination off
set confirm off
set print elements 6
set print frame-arguments none
set breakpoint pending on
break CNativeLocalCore3DSurface_tests.cpp:946
run
disable 1
catch throw
commands
  silent
  bt 10
  up 2
  info locals
  info args
  continue
end
break CNativeLocalCore3DSurface_tests.cpp:947
commands
  silent
  print complete
  continue
end
continue
