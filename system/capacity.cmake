# Static firmware builds reserve exactly the active command groups. The
# composition checks this against the C++ module counts at compile time.
set(EVENINGOS_COMMAND_CAPACITY 6) # help + system
if(EVENINGOS_VFS)
  math(EXPR EVENINGOS_COMMAND_CAPACITY "${EVENINGOS_COMMAND_CAPACITY} + 10")
  if(EVENINGOS_SCRIPTING)
    math(EXPR EVENINGOS_COMMAND_CAPACITY "${EVENINGOS_COMMAND_CAPACITY} + 1")
  endif()
  if(EVENINGOS_LUA)
    math(EXPR EVENINGOS_COMMAND_CAPACITY "${EVENINGOS_COMMAND_CAPACITY} + 1")
  endif()
  if(EVENINGOS_VI)
    math(EXPR EVENINGOS_COMMAND_CAPACITY "${EVENINGOS_COMMAND_CAPACITY} + 1")
  endif()
endif()
