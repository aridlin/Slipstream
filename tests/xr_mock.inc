// Simulated runtime events for the Linux GLES test. No physical headset required.
static XrSessionState nextState=XR_SESSION_STATE_UNKNOWN;
static bool sessionLive=false,frameLive=false,validPose=true,canRender=true;
static int submitted=0,skipped=0;
XrResult xrPollEvent(XrInstance, XrEventDataBuffer *event) {
    if(nextState==XR_SESSION_STATE_UNKNOWN) return XR_EVENT_UNAVAILABLE;
    XrEventDataSessionStateChanged data{XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED};
    data.state=nextState; nextState=XR_SESSION_STATE_UNKNOWN;
    std::memcpy(event,&data,sizeof data);
    return XR_SUCCESS;
}
XrResult xrBeginSession(XrSession,const XrSessionBeginInfo* b) {
    assert(!sessionLive && b->primaryViewConfigurationType==XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO);
    sessionLive=true; return XR_SUCCESS;
}
XrResult xrEndSession(XrSession) {
    assert(sessionLive && !frameLive);sessionLive=false;return XR_SUCCESS;
}
XrResult xrWaitFrame(XrSession,const XrFrameWaitInfo*,XrFrameState* f) {
    assert(sessionLive && !frameLive);
    f->predictedDisplayTime=60000000; f->shouldRender=canRender; return XR_SUCCESS;
}
XrResult xrBeginFrame(XrSession,const XrFrameBeginInfo*) {
    assert(!frameLive);frameLive=true;return XR_SUCCESS;
}
XrResult xrEndFrame(XrSession,const XrFrameEndInfo* e) {
    assert(frameLive && e->displayTime==60000000);
    frameLive=false;
    if(!e->layerCount){skipped++;return XR_SUCCESS;}
    auto layer=reinterpret_cast<const XrCompositionLayerProjection*>(e->layers[0]);
    assert(e->layerCount==1 && layer->viewCount==2);
    assert(layer->views[0].pose.position.x<layer->views[1].pose.position.x);
    assert(layer->views[1].subImage.imageRect.extent.width==896);
    submitted++;return XR_SUCCESS;
}
XrResult xrLocateSpace(XrSpace,XrSpace,XrTime time,XrSpaceLocation* v) {
    assert(time==60000000);
    v->locationFlags=validPose?XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|XR_SPACE_LOCATION_POSITION_VALID_BIT:0;
    v->pose={{0,0,0,1},{0,1.63f,0}};return XR_SUCCESS;
}
XrResult xrLocateViews(XrSession,const XrViewLocateInfo*,XrViewState* v,uint32_t cap,uint32_t* count,XrView* views) {
    assert(cap==2);*count=2;v->viewStateFlags=XR_VIEW_STATE_ORIENTATION_VALID_BIT|XR_VIEW_STATE_POSITION_VALID_BIT;
    for(int i=0;i<2;++i){
        views[i].pose={{0,0,0,1},{i?.032f:-.032f,1.63f,0}};
        views[i].fov={-.85f,.85f,.87f,-.87f};
    }
    return XR_SUCCESS;
}
XrResult xrSyncActions(XrSession,const XrActionsSyncInfo*) {return XR_SESSION_NOT_FOCUSED;}

