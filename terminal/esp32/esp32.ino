#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include "control.h"

DHT sensor(4,DHT22);
LiquidCrystal_I2C lcd(0x27,16,2);
QueueHandle_t latest;

void sample(void *) {
    Climate current={-999,0,SENSOR_FAULT};
    for (;;) {
        float t=sensor.readTemperature(), h=sensor.readHumidity();
        bool failed=isnan(t) || isnan(h) || digitalRead(27)==LOW;
        current=update_climate(current.state,failed?-999:lroundf(t*10),failed?0:lroundf(h*10));
        xQueueOverwrite(latest,&current);
        digitalWrite(18,current.state==COOLING);
        digitalWrite(19,current.state!=IDLE);
        lcd.clear();
        if (failed) lcd.print("SENSOR FAULT");
        else {
            lcd.print(t,1); lcd.print("C  "); lcd.print(h,1); lcd.print("%");
        }
        lcd.setCursor(0,1);
        lcd.print(current.state==COOLING ? "HOT   FAN ON" : "FAN OFF");
        Serial.printf("temp=%d hum=%d state=%d\n",current.temperature,current.humidity,current.state);
        vTaskDelay(pdMS_TO_TICKS(2100));
    }
}

void setup() {
    Serial.begin(115200);
    Serial2.begin(19200,SERIAL_8N1,16,17);
    pinMode(27,INPUT_PULLUP);
    pinMode(18,OUTPUT);
    pinMode(19,OUTPUT);
    Wire.begin(21,22);
    lcd.init();
    lcd.backlight();
    sensor.begin();
    latest=xQueueCreate(1,sizeof(Climate));
    configASSERT(latest);
    BaseType_t ok=xTaskCreate(sample,"climate",4096,NULL,2,NULL);
    configASSERT(ok==pdPASS);
}

void loop() {
    static Parser parser={};
    Climate c;
    if (xQueuePeek(latest,&c,pdMS_TO_TICKS(50))) {
        uint8_t response[13];
        while(Serial2.available()) {
            int n=receive_byte(&parser,Serial2.read(),c,response);
            if(n) Serial2.write(response,n);
        }
    }
    delay(2);
}
