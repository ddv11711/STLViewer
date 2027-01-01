#pragma once
#include <DirectXMath.h>

// Keep the initial orientation identical in the app and Explorer.
inline DirectX::XMMATRIX initialOrientation()
{
    using namespace DirectX;
    return XMMatrixLookToRH(XMVectorZero(), XMVectorSet(-0.8f,1.12f,-1.34f,0),
                            XMVectorSet(0,0,1,0));
}
