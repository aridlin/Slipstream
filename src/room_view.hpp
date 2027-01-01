#pragma once
#include <string>
struct RoomView {
    enum State { Off, Lobby, Join, Connecting, Waiting, Countdown, Flying, Down, Result, End, Error };
    State state=Off;
    bool coop=false, peerDown=false, ready=false,peerReady=false, reconnecting=false, pending=false;
    bool sprint = false, rivalLeft = false, fastCount = false;
    int outcomes[3]{-1, -1, -1};
    bool rematch() const { return sprint && state == End && !rivalLeft; }
    int heat() const { return (stage + 1) / 2; }
    int code=0,seat=0,stage=1,score[2]{},peerScrap=0, winner=-1,peerDeck=0;
    float countdown=0;
    std::string digits, message;
    bool active() const { return state!=Off; }
    bool overlay() const { return active() && state!=Flying; }
};
