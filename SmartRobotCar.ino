  #include <Wire.h>     // Handles I2C communication 
  #include <Adafruit_TCS34725.h>    // Library for RGB Sensor
  #include <LiquidCrystal_I2C.h>    // Controls the I2C LCD

  #define MUX_ADDR 0x70     // Address of the Multiplexer

  /* ---------------- PINS ---------------- */
  const int sensorLED[3] = {7, 8, 10}; // LED pins
  const int irChargePin = A1;   // IR sensor for charging station 
  const int irBlackPin = A0;    // IR sensor for counting Black

  volatile int blackCounter = 0;    // volatile int as without volatile it can cause program to read old values (used for interputs)
  volatile unsigned long lastBlackTime = 0; // unsigned long used for big numbers , volatile as value changes a lot 
  const unsigned long lockTime = 30000UL; //  const (cannot change ) A  30 second cooldown for the counter

  // Motor pins
  #define LM1 9   /* Pins for Left and Right Motor */
  #define LM2 6
  #define RM3 5
  #define RM4 3
  LiquidCrystal_I2C lcd(0x27, 16, 2); //configure LCD (Address of LCD)
  Adafruit_TCS34725 tcs[2] = {
    Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_16X),
    Adafruit_TCS34725(TCS34725_INTEGRATIONTIME_50MS, TCS34725_GAIN_16X), /*Channel 0 and 1 for both RGB Sensors and INTEGRATIONTIME time for sensor to collect light */
  };
  const int muxChannels[3] = {0, 1, 2}; // The 3 MUX Channels that are used 
  int nextSensor = 0;       // Current Sensor being Read
  bool waitingForSettle = false; // When True while waiting for settledelay
  unsigned long muxSwitchMillis = 0; // Set up variable for millis 
  const unsigned long settleDelay = 75UL; //( 75MS delay for the Swapping Between RGB Sensors )
  enum Cmd { CMD_FORWARD = 0, CMD_LEFT = 1, CMD_RIGHT = 2 };
  Cmd currentCmd = CMD_FORWARD;     //  Assigns a Number to the Words and sets the Current command to Forward )
  bool chargingActive = false;  // Prevents IR sensor at A1 from being activated until blackcounter == 1
  #define TRIG_PIN 11
  #define ECHO_PIN 10
  unsigned long lastUltraCheck = 0; 
  const unsigned long ultraInterval = 60; // 60 ms Delay Between each ultrasonic Check 
  bool obstacleDetected = false; //



  void selectMuxChannel(uint8_t channel) {
    Wire.beginTransmission(MUX_ADDR);
    Wire.write(1 << channel);
    Wire.endTransmission();
  }// Changes between the MUX channels by shifting the bits 


  void FORWARD() {
    digitalWrite(LM2, HIGH); 
    analogWrite(LM1, 191);
    digitalWrite(RM3, HIGH); 
    analogWrite(RM4, 186);
  }
  // Makes the car go forward
  void LEFT() {
    digitalWrite(LM1, HIGH); 
    analogWrite(LM2, 130);
    analogWrite(RM3, 190); 
    digitalWrite(RM4, HIGH);
  }
  // Makes the car turn Left
  void RIGHT() {
    digitalWrite(LM2, HIGH);
    analogWrite(LM1, 190);
    analogWrite(RM3, 130); 
    digitalWrite(RM4, HIGH);
  }
  // Makes the car turn Right
  void stopCar() {
    digitalWrite(LM1, HIGH); 
    digitalWrite(LM2, HIGH);
    digitalWrite(RM3, HIGH);
    digitalWrite(RM4, HIGH);
  }
  // Brakes the Car

  void checkChargingTrigger() {

    // A1 only reads after blackcounter == 1
    if (blackCounter != 1) return; // If blackCounter is less not 1 Stops Void from running 

    static bool lastState = HIGH; // Sets last state at high
    bool currentState = digitalRead(irChargePin); // Reads output of ir sensor for charging

    if (lastState == HIGH && currentState == LOW) {
      chargingActive = true;
    }
    // If it was high then changed to low means object is detected and sets chargingActive to be true ( Used in loop later)
    lastState = currentState;
    // Updates the currentstate to laststate
  }



  String detectColor(uint8_t sensorNum, uint16_t R, uint16_t G, uint16_t B) {
    if(sensorNum == 0) { // Sensor 1
      if((R > 1300) && (G > 900) && (B > 500) ) return "White" ;
      if((R > 900 ) && (G < 400) && (B < 400)) return "Red";   
      if((B > 350) && (G < 850) && (R < 700))  return "Blue"; 
      if((B < 450 ) && (G > 500) && (R > 590))  return "Green";    
    }
    else if(sensorNum == 1) { // Sensor 2
      if((R > 1500) && (G > 900) && (B > 500) ) return "White" ;
      if((R > 1000)&& (G < 400) && (B < 400)) return "Red";   
      if((B > 400) && (G < 850) && (R < 700))  return "Blue"; 
      if((B < 450) && (G > 600) && (R > 700))  return "Green";  
    }
    return "Unknown";
  } // Conditions of the colour sensor for both RGB sensor 0 and 1 (Each contains different values due to RGB sensor's having different qualities)

  void normalTrack() {
    if (!waitingForSettle) {    //Checks if the program is currently switching channels
      selectMuxChannel(muxChannels[nextSensor]);
      muxSwitchMillis = millis();
      waitingForSettle = true;
      return; 
    } // If its not it changes the MUX channel and settle waiting for settle to high again to start the settledelay again and start a timer for how long it has been on that channel
    if (millis() - muxSwitchMillis >= settleDelay) { // Checks if the timer is longer than the settle delay (ready to read)
      uint16_t r,g,b,c;
      tcs[nextSensor].getRawData(&r,&g,&b,&c);
      String color = detectColor(nextSensor, r, g, b);
      // Takes reading from the RGB Sensor then check with detectcolour and returns the colour value 
      if (color == "White") currentCmd = CMD_FORWARD;
      else if (nextSensor == 0 && (color == "Red" || color == "Blue")) currentCmd = CMD_RIGHT;
      else if (nextSensor == 1 && (color == "Red" || color == "Blue")) currentCmd = CMD_LEFT;
      else currentCmd = CMD_FORWARD;
      // sensor 0 detects red / blue sets currentCMD to right so the car turn right if sensor 1 detects red / blue currentCMD set to Left and the car turns left
      waitingForSettle = false; // Makes it false so that the code knows it is ready to switch channels then start the reading process again 
      nextSensor = (nextSensor + 1) % 2; /*If current channel is 0 then + 1 and after moduls 2 it gives a 1 then next sensor will be set as 1
                                          If current channel is 1 then + 1 and after moduls 2 it gives a 0 then next sensor will be set as 0 so a constant loop */
      
    }
  }

  void ChargingTrack() {
    if (!waitingForSettle) {
      selectMuxChannel(muxChannels[nextSensor]);
      muxSwitchMillis = millis();
      waitingForSettle = true;
      return;
    }// If its not it changes the MUX channel and settle waiting for settle to high again to start the settledelay again and start a timer for how long it has been on that channel
    if (millis() - muxSwitchMillis >= settleDelay) {  // Checks if the timer is longer than the settle delay (ready to read)
      uint16_t r,g,b,c;
      tcs[nextSensor].getRawData(&r,&g,&b,&c);
      String color = detectColor(nextSensor, r, g, b);
      // Takes reading from the RGB Sensor then check with detectcolour and returns the colour value 
      if (color == "White") currentCmd = CMD_FORWARD;
      else if (nextSensor == 0 && (color == "Green" || color == "Blue")) currentCmd = CMD_RIGHT;
      else if (nextSensor == 1 && (color == "Green" || color == "Blue")) currentCmd = CMD_LEFT;
      else currentCmd = CMD_FORWARD;
    // sensor 0 detects green / blue sets currentCMD to right so the car turn right if sensor 1 detects green / blue currentCMD set to Left and the car turns left
      waitingForSettle = false; // Ready to start loop again for path 
      nextSensor = (nextSensor + 1) % 2; /*If current channel is 0 then + 1 and after moduls 2 it gives a 1 then next sensor will be set as 1
                                          If current channel is 1 then + 1 and after moduls 2 it gives a 0 then next sensor will be set as 0 so a constant loop */
    }
  }


  byte fill0[8] = {0,0,0,0,0,0,0,0};  // Sets up Custom Characters 0 = No pixels 31 = All Pixels
  byte fill5[8] = {31,31,31,31,31,31,31,31};

  void createBatteryChars() {
    lcd.createChar(0, fill0); // Custom character for No pixels
    lcd.createChar(1, fill5); // Custom character for Full block
  }

  void displayChargingFinal() {
    selectMuxChannel(2);
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Charging..."); // Selects Channel 2 then clears the LCD , Set the cursor to 0,0 (Top Left) and prints Charging 

    for (int i = 0; i <= 10; i++) {
      delay(3000);
      int percent = i * 10;

      lcd.setCursor(0,1);
      lcd.print("                ");
      lcd.setCursor(0,1);
      lcd.print(percent);
      lcd.print("%"); // Sets the Cursor at 0,1 and clear the bottom row and sets cursor at 0,1 and prints (precent and %)

      int blocks = map(percent, 0, 100, 0, 10); // map converts the values into a range (0 - 100 to 0 - 10)
      for (int j=0;j<10;j++){
        lcd.setCursor(6+j,1);
        lcd.write(j < blocks ? 1 : 0);
      }
    } // Sets the  the cursor to start at 6 then when j = 1 it moves to 7,1 and does a check if j is less than 10 it prints out a block(1) if its more than 10 then prints empty block (0)
    

    lcd.clear();
    lcd.print("Fully Charged!");
  }


    void ultrasonicTask() {
    if (millis() - lastUltraCheck < ultraInterval) return; // Check if it has been 60ms since last ultrasonic activation (If yes return) 
    lastUltraCheck = millis(); //set up timer for future checks

    digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2); //stabalize
    digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10); //Sends pulse out of trig
    digitalWrite(TRIG_PIN, LOW);
    
    long duration = pulseIn(ECHO_PIN, HIGH, 20000); //waits for echo to go high (Waits for maximum of 20000mircoseconds)
    float distance = duration * 0.034 / 2; // Uses Duration to calculate distance

    if (distance > 0 && distance < 10) {
      obstacleDetected = true;
      stopCar();
      selectMuxChannel(2);
      lcd.clear();
      lcd.print("MOVE");
    } else obstacleDetected = false;
    // If the distance is between 0 to 10 stops car , display "MOVE" on LCD if not widthin the range of 0 to 10 obstacleDetected set as false (So the code in loop can continue)
  }


  ISR(PCINT1_vect) { // If a change in the sensor input is detected starts program
    if (digitalRead(irBlackPin) == LOW) {
      unsigned long now = millis();
      if (now - lastBlackTime > lockTime) {
        blackCounter++;
        lastBlackTime = now;
      }
    }
  }
  // If the sensor reads black (Low) starts a timer then if its more than 30s it adds a count to the black counter and restarts the 30s timer 

  void setup() {
  Wire.begin(); // Sets up I2C communication
  Serial.begin(9600); // Used to set up the serial monitor (can be used as to debug )

    PCICR |= (1 << PCIE1); // Sets A0 to A5 to interput (General)
    PCMSK1 |= (1 << PCINT8); //Sets A0 to the interupt pin (Specify pin)

    pinMode(LM1, OUTPUT);
    pinMode(LM2, OUTPUT);
    pinMode(RM3, OUTPUT);
    pinMode(RM4, OUTPUT);
    pinMode(irBlackPin, INPUT);
    pinMode(irChargePin, INPUT);
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);
    /*Sets up motor trig of ultrasonic to Output
      Sets up Echo ir for detecting black and ir for detecting charging station to Input  */
    selectMuxChannel(2); //selects channel 2 as its stable (Doesnt keep changing) to provide a safe reading as channels 0 and 1 constantly change
    lcd.init(); // Sets up LCD
    lcd.backlight(); // Turns on LCD backlight
    createBatteryChars(); // Prepares custom Icons for LCD (For charging routine)

    for (int i=0;i<2;i++){
      pinMode(sensorLED[i], OUTPUT);
      digitalWrite(sensorLED[i], HIGH);
      selectMuxChannel(muxChannels[i]);
      delay(80);
      tcs[i].begin();
    } // Turns on the RGB's Led and selects that channel then selects channel (Simplifies the initlization of the RGB Sensors)
  }


  void loop() {

    ultrasonicTask();
    if (obstacleDetected) return;
    // Starts ultrasonic void and if it returns HIGH it returns (Stop all the other programms in this loop temporarily )
    checkChargingTrigger();   // A1 sensor handled here
    lcd.clear(); // Clears LCD For After Move is displayed
    if (blackCounter < 1) {
      normalTrack();
      if (currentCmd == CMD_LEFT) LEFT();
      else if (currentCmd == CMD_RIGHT) RIGHT();
      else FORWARD();
    }
    /* If the blackcounter is less than 1 (Completed less than 1 loop ) Does the Normal route and if currentcmd is left then turn left
    if currentcmd is turn right then turn right else forward  (Avoids Red and Blue )*/
    if (blackCounter == 1 ){
      ChargingTrack();
      if (currentCmd == CMD_LEFT) LEFT();
      else if (currentCmd == CMD_RIGHT) RIGHT();
      else FORWARD();
    } 
    // If blackcounter is = 1 then changes to Charging loop so avoid Green and Blue
    
    if (blackCounter == 1 && chargingActive && digitalRead(irChargePin) == LOW){
      
      stopCar();
      displayChargingFinal();
      while(1);
    }
    // If its in the chargingroute and if the chargingpin detects an object stops car and plays charging animation and after that stops whole program
  }








