#include "ns3/log.h"
#include "ns3/object.h" 
#include "ns3/buffer.h" 
#include <cstdint>      
#include <iostream>     

NS_LOG_COMPONENT_DEFINE("BufferApiTest");

namespace ns3 {

void TestBufferFunctionality() {
    NS_LOG_FUNCTION_NOARGS();

    uint8_t rawData[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    uint32_t dataSize = 5;

    NS_LOG_INFO("Attempting to create Buffer using constructor: Buffer(const uint8_t*, uint32_t)");
    Buffer testBuffer1;
    testBuffer1.AddAtEnd(dataSize);
    {
        // 使用作用域隔离第一个 it
        Buffer::Iterator it = testBuffer1.Begin(); // ✅ 第一个it在此作用域内
        it.Write(rawData, dataSize);
    } // it在此处超出作用域

    if (testBuffer1.GetSize() == dataSize) {
        NS_LOG_INFO("SUCCESS: testBuffer1 created. Size: " << testBuffer1.GetSize());
        uint8_t checkData[5];
        testBuffer1.CopyData(checkData, dataSize);
        if (checkData[0] == 0x01 && checkData[4] == 0x05) {
             NS_LOG_INFO("SUCCESS: testBuffer1 data correct.");
        } else {
             NS_LOG_ERROR("FAILURE: testBuffer1 data error.");
        }
    } else {
        NS_LOG_ERROR("FAILURE: testBuffer1 size mismatch. Actual: " << testBuffer1.GetSize() 
                     << ", Expected: " << dataSize);
    }

    NS_LOG_INFO("Attempting to use Buffer::AddAtEnd(const uint8_t*, uint32_t)");
    Buffer testBuffer2;
    uint32_t originalSize = testBuffer2.GetSize();
    testBuffer2.AddAtEnd(dataSize);
    // 使用新变量名 it2 ✅
    Buffer::Iterator it2 = testBuffer2.Begin(); // 修改此处
    it2.Next(originalSize);
    it2.Write(rawData, dataSize); // 修改此处

    if (testBuffer2.GetSize() == dataSize) {
        NS_LOG_INFO("SUCCESS: testBuffer2 filled. Size: " << testBuffer2.GetSize());
    } else {
        NS_LOG_ERROR("FAILURE: testBuffer2 size mismatch. Actual: " << testBuffer2.GetSize()
                     << ", Expected: " << dataSize);
    }

    NS_LOG_INFO("Attempting to use Buffer::AddAtEnd(const Buffer&)");
    Buffer testBuffer3;
    testBuffer3.AddAtEnd(testBuffer2);
    if (testBuffer3.GetSize() == testBuffer2.GetSize()) {
         NS_LOG_INFO("SUCCESS: testBuffer3 filled. Size: " << testBuffer3.GetSize());
    } else {
        NS_LOG_ERROR("FAILURE: testBuffer3 size mismatch. Actual: " << testBuffer3.GetSize()
                     << ", Expected: " << testBuffer2.GetSize());
    }
}

} // namespace ns3