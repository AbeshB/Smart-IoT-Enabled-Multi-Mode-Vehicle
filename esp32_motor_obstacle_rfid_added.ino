// L298N Motor Driver
// 4 DC Motors, 2 Motors on the left, 2 Motors on the right

// Blynk Credentials
#define BLYNK_TEMPLATE_ID "TMPL3iKoTGqFj"
#define BLYNK_TEMPLATE_NAME "esp32 car wifi updated"
#define BLYNK_AUTH_TOKEN "iuf0dfHzbktsIp5f17ibzm3dJWCNNqNg"

#define BLYNK_PRINT Serial  // Enables Blynk debug output to Serial monitor

// ================ LIBRARIES =================
#include <WiFi.h>            // Library for ESP32 WiFi functions
#include <BlynkSimpleEsp32.h>  // Blynk library for ESP32
#include <SPI.h>             // Required for RFID communication
#include <MFRC522.h>         // Library for RFID module

// ================ WIFI CREDENTIALS =================
char auth[] = BLYNK_AUTH_TOKEN;  // Using the auth token defined earlier
char ssid[] = "Ayush's Laptop";    // WiFi network name
char pass[] = "12345678";        // WiFi password

// ================ PIN DEFINITIONS =================
// Motor Driver (L298N) Connections
const int ENA = 13;  // Enable pin for left motor (PWM speed control)
const int IN1 = 12;  // For left motor forward
const int IN2 = 14;  // For left motor backward
const int ENB = 27;  // Enable pin for right motor (PWM speed control)
const int IN3 = 26;  // For right motor backward
const int IN4 = 25;  // For right motor forward

// Ultrasonic Distance Sensor HC-SR04
const int trigPin = 33;  // Trigger pin for ultrasonic sensor
const int echoPin = 32;  // Echo pin for ultrasonic sensor

// Horn (buzzer) pin
const int Horn = 4;     // Pin connected to the car's horn/buzzer

// For the ESP32, the default hardware SPI pins are:

// SCK (Serial Clock): GPIO 18
// MOSI (Master Out Slave In): GPIO 23
// MISO (Master In Slave Out): GPIO 19

#define RFID_SS_PIN    5   // SDA/SS pin 
#define RFID_RST_PIN   2   // RST pin

// ================ RFID MODULE INITIALIZATION =================
MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);  // Create MFRC522 instance

// ================ AUTHORIZED UIDs =================
// Add UIDs of authorized RFID cards/tags (add your own tag UIDs here)
byte authorizedUIDs[][4] = {
  {0x4B, 0x17, 0xE2, 0x00},  // UID 1
  {0x75, 0x8B, 0xD6, 0x00},  // UID 2
  {0xF4, 0x91, 0x31, 0x03},  // UID 3
  {0x2B, 0x55, 0xC0, 0x01},  // UID Tag 
  {0x73, 0x95, 0xD4, 0x2D},  // AB UID
  {0x33, 0x19, 0xCF, 0xF5},  // AV UID
  {0x63, 0xED, 0x38, 0x2D}   // AM UID
};

// ================ AUTHORIZATION VARIABLES =================
bool isAuthorized = false;  // Flag to track if current user is authorized, initially false
unsigned long authTimeoutStart = 0;  // When authorization started, initially 0
const unsigned long AUTH_TIMEOUT = 1800000;  // Authorization timeout (set to 30 mins in milliseconds)

// ================ MOTOR SPEED CONSTANTS =================
int motorSpeed = 300;     // Normal forward/backward speed (PWM value)
const int turnSpeed = 100;      // Speed for turning in place
const int diagonalSpeed_high = 300;   // Rotation speed for diagonal movement high
const int diagonalSpeed_low = 130;   // Rotation speed for diagonal movement low
const int STOP_DISTANCE = 100;   // Distance in cm when car triggers obstacle avoidance function

// ================ CONTROL VARIABLES =================
// Flags to track which buttons are pressed in the Blynk app
// volatile keyword is used to indicate that a variable's value will be modified in the program by something such as an interrupt service routine.
volatile bool forwardPressed = false;   // Forward button state
volatile bool backwardPressed = false;  // Backward button state
volatile bool leftPressed = false;      // Left button state
volatile bool rightPressed = false;     // Right button state

// Obstacle avoidance variables
bool avoidingObstacle = false;         // Flag to indicate if car is in obstacle avoidance mode

// Distance measurement timing
const unsigned long distanceInterval = 100; // How often to update distance display (100ms)(time)
unsigned long lastDistanceCheck = 0;        // Last time distance was checked
int lastDistance = 100;                     // Stores the most recent distance measurement (initially set to 100cm)

// ================ RFID SCANNING FUNCTION =================
void checkRFID() 
{
  // Check if a new card is present
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;
    
  // Get the UID of the card
  byte cardUID[4];
  for (byte i = 0; i < 4; i++) 
  {
    cardUID[i] = rfid.uid.uidByte[i];
  }
  
  // Check if the scanned card matches any authorized UIDs
  bool foundMatch = false;  // Initialize to false - no match found yet

  for (byte i = 0; i < sizeof(authorizedUIDs) / sizeof(authorizedUIDs[0]); i++)
  //outer loop to iterate over all the available authorized UIDs stored
  {
      bool currentMatch = true;  // Assume current UID might match
      
      //inner loop to iterate over each byte of the UID
      for (byte j = 0; j < 4; j++) 
      {
          if (cardUID[j] != authorizedUIDs[i][j]) 
          {
              currentMatch = false;  // This specific UID doesn't match
              break;
          }
      }
      
      if (currentMatch) 
      {
          foundMatch = true;  // We found a matching UID!
          break;  // No need to check other UIDs
      }
  }
  // After the loops, foundMatch tells us if ANY authorized UID matched
  // Authorized access
  if (foundMatch) 
  {
    isAuthorized = true; // Grant access
    authTimeoutStart = millis(); //To store the time when the authorization started
    
    // Feedback for successful authentication (beep once)
    digitalWrite(Horn, HIGH);
    delay(100);
    digitalWrite(Horn, LOW);
    
    // Update Blynk with authorization status
    Blynk.virtualWrite(V7, "Authorized");
    
    Serial.println("Authorized access granted!");
  } 

  // Unauthorized access attempt
  else 
  {
    isAuthorized = false; // Deny access
    
    // Feedback for unsuccessful authentication (beep twice)
    digitalWrite(Horn, HIGH);
    delay(100);
    digitalWrite(Horn, LOW);
    delay(100);
    digitalWrite(Horn, HIGH);
    delay(100);
    digitalWrite(Horn, LOW);
    
    // Update Blynk with authorization status
    Blynk.virtualWrite(V7, "Unauthorized");
    
    Serial.println("Unauthorized access denied!");
  }
  
  // Halt PICC(Proximity Integrated Circuit Card) and PCD(Proximity Coupling Device) stop encryption
  // MFRC522 readers use Crypto1 encryption to communicate securely with MIFARE cards
  rfid.PICC_HaltA(); // This tells the current card to stop responding until it's physically removed from the reader's field and presented again
  rfid.PCD_StopCrypto1(); // Stops the encryption on the RFID reader device
}

// ================ DISTANCE MEASUREMENT FUNCTION =================
// Function to get distance from ultrasonic sensor
int measureDistance() 
{
  // Without static, lastTrigger would reset to 0 every time the function runs
  static unsigned long lastTrigger = 0;  // Timestamp of last trigger

  // millis() is a built-in Arduino/ESP8266 function that returns the number of milliseconds since the microcontroller started running the program. 
  // It's commonly used for timing operations without blocking code execution:
  if (millis() - lastTrigger < 50) return lastDistance;  // Rate limit measurements
  
  // Trigger Pin: When set HIGH for at least 10 microseconds, it causes the sensor to emit ultrasonic pulses (sound waves humans can't hear).
  // Echo Pin: This pin goes HIGH when the ultrasonic pulses are sent and stays HIGH until the echoes return. 
  // The duration this pin stays HIGH is proportional to the distance to the object. 
  // When these waves bounce off objects and return, the echo pin's state changes.
  // Standard HC-SR04 ultrasonic measurement procedure
  digitalWrite(trigPin, LOW);      // Ensure trigger pin is LOW
  delayMicroseconds(2);            // Short delay
  digitalWrite(trigPin, HIGH);     // Send 10 microsecond pulse
  delayMicroseconds(10);           // Hold pulse for 10 microseconds
  digitalWrite(trigPin, LOW);      // End pulse
  
  // pulseIn(pin, value, timeout) function measures the duration of a pulse on a pin
  // It returns the length of the pulse in microseconds, or 0 if no pulse starts before the timeout.
  // pin: The pin to read from
  // value: The pulse state to measure (HIGH or LOW)
  // timeout: maximum time to wait (in microseconds) (Optional) 
  long duration = pulseIn(echoPin, HIGH, 20000);   // Measure time for echo to return (timeout after 20 ms/20000 us)
  
  // Speed of sound in air at 20 degree's C = 343 m/s
  // Convert time to distance in cm (speed of sound: 0.0343 cm/microsecond, divide by 2 for round trip)
  int distance = duration ? (duration * 0.0343) / 2 : lastDistance; //Distance = speed * time
  
  // Filter out unreasonable values (>5m or ≤0)
  if (distance > 500 || distance <= 0) 
  {
    distance = lastDistance;  // Keep previous valid measurement
  }
  
  lastDistance = distance;     // Update last distance with the current distance for next iteration
  lastTrigger = millis();      // Update the timestamp
  return distance;             // Return distance in cm
}

// ================ MOTOR CONTROL FUNCTION =================
// Main function to update motor states based on button presses and obstacles
void updateMotors() 
{
  // Check authorization first
  if (!isAuthorized) {
    // If not authorized, ensure motors are stopped
    analogWrite(ENA, 0);  // Stop left motor
    analogWrite(ENB, 0);  // Stop right motor
    return;  // Exit function - no motor control allowed
  }
  /*
  // Check if authorization has timed out
  if (millis() - authTimeoutStart >= AUTH_TIMEOUT) {
    isAuthorized = false;
    Blynk.virtualWrite(V7, "Timeout - Scan card");
    return;  // Exit function - authorization timed out
  }
  */
  // First measure distance to any obstacles in front
  int distance = measureDistance();
  
  // Send current distance to Blynk app display (V5 virtual pin)
  unsigned long now = millis();
  if (now - lastDistanceCheck >= distanceInterval) 
  {
    Blynk.virtualWrite(V5, distance);  // Update distance in app
    lastDistanceCheck = now;
  }
  
  // ---- OBSTACLE AVOIDANCE MODE ----
  // If we're currently in obstacle avoidance mode
  if (avoidingObstacle) 
  {
    // Continue backing up until we reach a safe distance
    if (distance <= 50) 
    {
      // Not safe yet - continue moving backward
      digitalWrite(IN1, LOW);     
      digitalWrite(IN2, HIGH);    // Left motor direction: backward
      digitalWrite(IN3, HIGH);    // Right motor direction: backward
      digitalWrite(IN4, LOW);
      analogWrite(ENA, motorSpeed);  // Set left motor speed
      analogWrite(ENB, motorSpeed);  // Set right motor speed
    } 
    else 
    {
      // We've reached a safe distance, stop backing up
      avoidingObstacle = false;   // Exit obstacle avoidance mode
      analogWrite(ENA, 0);        // Stop left motor
      analogWrite(ENB, 0);        // Stop right motor
    }
    return;  // Skip normal control flow during avoidance
  }

  // ---- OBSTACLE DETECTION ----
  // If we're trying to go forward and there's an obstacle closer than STOP_DISTANCE
  if (distance <= STOP_DISTANCE && forwardPressed)
  {
    // Obstacle detected - cancel forward movement
    forwardPressed = false;
    Blynk.virtualWrite(V0, 0);     // Reset forward button in app
    avoidingObstacle = true;       // Enter obstacle avoidance mode
    return;  // Skip to next loop iteration
  }

  // ---- STOP CONDITION ----
  // If no directional buttons are pressed, stop the motors
  if(!forwardPressed && !backwardPressed && !leftPressed && !rightPressed) 
  {
    analogWrite(ENA, 0);  // Stop left motor
    analogWrite(ENB, 0);  // Stop right motor
    return;
  }

  // ---- MOVEMENT CONTROL ----
  // The following conditions handle different movement combinations
  
  // Forward-left diagonal movement
  if(forwardPressed && leftPressed && !backwardPressed && !rightPressed) 
  {
    digitalWrite(IN1, HIGH);   // Left motor forward
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);   // Right motor forward
    analogWrite(ENA, diagonalSpeed_low); // Left motor slower speed for left turning
    analogWrite(ENB, diagonalSpeed_high);   // Right motor higher speed for left turning
    return;
  }

  // Forward-right diagonal movement
  if(forwardPressed && rightPressed && !backwardPressed && !leftPressed) 
  {
    digitalWrite(IN1, HIGH);   // Left motor forward
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);   // Right motor forward
    analogWrite(ENA, diagonalSpeed_high);   // Left motor higher speed for right turning
    analogWrite(ENB, diagonalSpeed_low); // Right motor slower speed for right turning
    return;
  }

  // Backward-left diagonal movement
  if(backwardPressed && leftPressed && !forwardPressed && !rightPressed) 
  {
    digitalWrite(IN1, LOW);    
    digitalWrite(IN2, HIGH);  // Left motor backward
    digitalWrite(IN3, HIGH);  // Right motor backward
    digitalWrite(IN4, LOW);
    analogWrite(ENA, diagonalSpeed_low); // Left motor slower speed for left turning
    analogWrite(ENB, diagonalSpeed_high);  // Right motor higher speed for left turning
    return;
  }

  // Backward-right diagonal movement
  if(backwardPressed && rightPressed && !forwardPressed && !leftPressed) 
  {
    digitalWrite(IN1, LOW);    
    digitalWrite(IN2, HIGH);   // Left motor backward
    digitalWrite(IN3, HIGH);   // Right motor backward
    digitalWrite(IN4, LOW);
    analogWrite(ENA, diagonalSpeed_high);   // Left motor higher speed for right turning
    analogWrite(ENB, diagonalSpeed_low); // Right motor slower speed for right turning
    return;
  }

  // Forward movement (straight)
  if(forwardPressed && !backwardPressed && !leftPressed && !rightPressed) 
  {
    digitalWrite(IN1, HIGH);   // Left motor forward
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);   // Right motor forward
    analogWrite(ENA, motorSpeed);  // Full speed
    analogWrite(ENB, motorSpeed);  // Full speed
    return;
  }

  // Backward movement (straight)
  if(backwardPressed && !forwardPressed && !leftPressed && !rightPressed) 
  {
    digitalWrite(IN1, LOW);    
    digitalWrite(IN2, HIGH);   // Left motor backward
    digitalWrite(IN3, HIGH);   // Right motor backward
    digitalWrite(IN4, LOW);
    analogWrite(ENA, motorSpeed);  // Full speed
    analogWrite(ENB, motorSpeed);  // Full speed
    return;
  }

  // Left turn (rotate in place)
  if(leftPressed && !forwardPressed && !backwardPressed && !rightPressed) 
  {
    digitalWrite(IN1, LOW);    // Left motor backward
    digitalWrite(IN2, HIGH);
    digitalWrite(IN3, LOW);    // Right motor forward
    digitalWrite(IN4, HIGH);
    analogWrite(ENA, turnSpeed);  // Turn speed
    analogWrite(ENB, turnSpeed);  // Turn speed
    return;
  }

  // Right turn (rotate in place)
  if(rightPressed && !forwardPressed && !backwardPressed && !leftPressed) 
  {
    digitalWrite(IN1, HIGH);   // Left motor forward
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, HIGH);   // Right motor backward
    digitalWrite(IN4, LOW);
    analogWrite(ENA, turnSpeed);  // Turn speed
    analogWrite(ENB, turnSpeed);  // Turn speed
    return;
  }
}

// ================ BLYNK APP CONTROLS =================
// These functions handle virtual pin events from the Blynk app

// Forward button (V0)
BLYNK_WRITE(V0) 
{ 
  int value = param.asInt();  // Get button state (1=pressed, 0=released)
  
  // Ignore control if not authorized
  if (!isAuthorized) {
    Blynk.virtualWrite(V0, 0);  // Reset button in app
    return;
  }
  
  // Safety check - don't allow forward if obstacle is too close
  if (value && lastDistance <= STOP_DISTANCE) 
  {
    Blynk.virtualWrite(V0, 0);  // Reset button in app
    return;
  }
  
  forwardPressed = value;  // Update button state
  updateMotors();          // Update motor control
}

// Backward button (V1)
BLYNK_WRITE(V1) 
{ 
  // Ignore control if not authorized
  if (!isAuthorized) {
    Blynk.virtualWrite(V1, 0);  // Reset button in app
    return;
  }
  
  backwardPressed = param.asInt();  // Update button state
  updateMotors();                   // Update motor control
}

// Left button (V2)
BLYNK_WRITE(V2) 
{ 
  // Ignore control if not authorized
  if (!isAuthorized) {
    Blynk.virtualWrite(V2, 0);  // Reset button in app
    return;
  }
  
  leftPressed = param.asInt();  // Update button state
  updateMotors();              // Update motor control
}

// Right button (V3)
BLYNK_WRITE(V3) 
{ 
  // Ignore control if not authorized
  if (!isAuthorized) {
    Blynk.virtualWrite(V3, 0);  // Reset button in app
    return;
  }
  
  rightPressed = param.asInt();  // Update button state
  updateMotors();               // Update motor control
}

// Horn button (V4)
BLYNK_WRITE(V4) 
{ 
  // Allow horn even if not authorized
  digitalWrite(Horn, param.asInt());  // Control horn directly (on/off)
}

// Speed control slider (V6)
BLYNK_WRITE(V6) 
{ 
  // Ignore control if not authorized
  if (!isAuthorized) 
  {
    Blynk.virtualWrite(V6, motorSpeed);  // Reset slider to current value
    return;
  }
  
  motorSpeed = param.asInt();  // Update motorSpeed with slider value
  updateMotors();              // Update motor control with new speed
}

// Manual authorization via app (V8) - for testing/override
BLYNK_WRITE(V8) 
{
  if (param.asInt() == 1) 
  {
    isAuthorized = true;
    authTimeoutStart = millis();
    Blynk.virtualWrite(V7, "Authorized (Manual)");
  } 
  else 
  {
    isAuthorized = false;
    Blynk.virtualWrite(V7, "Scan card");
  }
}

// ================ SETUP FUNCTION =================
void setup() 
{
  // Set up motor control pins as outputs
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  
  // Set up ultrasonic sensor pins
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  // Set up horn pin
  pinMode(Horn, OUTPUT);

  // Initialize serial communication for debugging
  Serial.begin(115200);
  Serial.println("ESP32 DC Motor Control with L298N and RFID Authentication");
  
  // Ensure motors are stopped initially
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
  
  // Initialize RFID
  SPI.begin();        // Initialize SPI bus
  rfid.PCD_Init();    // Initialize RFID module
  Serial.println("RFID Reader initialized. Scan your card to begin.");
  
  // Connect to Blynk cloud server
  Blynk.begin(auth, ssid, pass, "blynk.cloud", 80);

  // Initialize slider value in the app to match default motorSpeed
  Blynk.virtualWrite(V6, motorSpeed);
  
  // Initialize authorization status indicator in app
  Blynk.virtualWrite(V7, "Scan card");
}

// ================ MAIN LOOP =================
void loop() 
{
  Blynk.run();  // Handle Blynk communication
  
  // Check for RFID cards
  checkRFID();
  
  // Periodically check distance and update motors
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate >= 200) 
  {  // Every 200ms
    updateMotors();  // Update distance reading and motor control
    lastUpdate = millis();
  }
  
  // Check if authorization has timed out
  if (isAuthorized && (millis() - authTimeoutStart >= AUTH_TIMEOUT)) {
    isAuthorized = false;
    Blynk.virtualWrite(V7, "Timeout - Scan card");
    
    // Stop all motors
    analogWrite(ENA, 0);
    analogWrite(ENB, 0);
    
    // Reset all button states in the app
    Blynk.virtualWrite(V0, 0);
    Blynk.virtualWrite(V1, 0);
    Blynk.virtualWrite(V2, 0);
    Blynk.virtualWrite(V3, 0);
    Blynk.virtualWrite(V8, 0);
    
    // Reset control variables
    forwardPressed = false;
    backwardPressed = false;
    leftPressed = false;
    rightPressed = false;
  }
}