target_sources(${PROJECT_NAME}
    PRIVATE
        BrnTrafficJob.cpp
        BrnUpdateVehiclesJob.cpp
        BrnUpdateVehiclesJob_MoveToTarget.cpp
        Traffic.cpp
        TrafficCommon.cpp
        TrafficJob.cpp

    PUBLIC
        BrnTrafficJob.h
        BrnTrafficSwerveWatch.h
        BrnUpdateVehiclesJob.h
        Traffic.h
        TrafficCommon.h
        TrafficJob.h
)
