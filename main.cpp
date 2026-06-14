#include "mbed.h"



// =========================================================================

// 1. 하드웨어 핀 및 센서 정의 (현재 연결하신 상태 그대로 유지)

// =========================================================================

DigitalOut trig(D9);       // 초음파 센서 송신 핀 (D9) -> 접근 감지용

DigitalIn  echo(D8);       // 초음파 센서 수신 핀 (D8)

AnalogIn   cds(A0);        // 조도 센서 아날로그 입력 핀 (A0) -> 밤/낮 판별용

DigitalIn  pir(D10);       // PIR 움직임 감지 센서 핀 (D10) -> 침입자 움직임 포착용

DigitalIn  button(D11);    // 외부 수동 제어 푸시 버튼 핀 (D11) -> 2선 직결 방식



PwmOut     green_led(D3);  // 조명 1: 밤에 자동으로 켜지는 야간 방범등 (D3 - PWM 제어)

DigitalOut blue_led(D2);   // 조명 2: 버튼으로 ON/OFF 토글하는 수동 방범등 (D2)

DigitalOut red_led(D5);    // 경고등: 움직임 감지 시 강력하게 깜박이는 적색 경고등 (D5)

DigitalOut buzzer(D4);     // 경보음: 제한거리 이내 물체 접근 시 울리는 경고 부저 (D4)



// =========================================================================

// 2. 동시 작동(Non-blocking) 멀티태스킹 제어용 타이머 및 변수

// =========================================================================

Timer system_timer;        // 밀리초(ms) 단위 시스템 시계 타이머



int last_ultrasonic_time = 0; // 초음파 거리 측정 주기를 관리하는 타이머 변수

int last_red_led_time = 0;    // 빨간색 경고등 깜박임 주기를 관리하는 타이머 변수

int last_button_time = 0;     // 버튼 디바운싱(오작동 방지) 주기를 관리하는 변수

int last_buzzer_time = 0;     // 부저 경고 주파수 생성을 위한 타이머 변수



bool distance_alarm = false;  // 사람 접근 경보 활성화 플래그



int main() {

    // 내부 풀업 저항 활성화 (외부 저항 없이 선 2개로 버튼을 쓰기 위한 필수 설정)

    button.mode(PullUp);

    

    // PWM 주기 설정 (초록색 LED 방범등의 밝기를 부드럽게 조절하기 위해 1ms 주기로 설정)

    green_led.period(0.001f); 

    

    // 메인 시스템 타이머 시작

    system_timer.start();



    while(1) {

        // 4개 기능이 동시에 굴러가도록 현재 경과 시간(ms)을 실시간 리딩

        int current_time = system_timer.read_ms();



        // =========================================================================

        // 기능 1: 사람 접근 시 경고음 시스템 (초음파 거리측정 및 부저 제어)

        // =========================================================================

        // 100ms마다 보드 멈춤 없이 주기적으로 거리를 스캔 

        if (current_time - last_ultrasonic_time >= 100) {

            last_ultrasonic_time = current_time;



            // Trig 핀으로 10us 펄스를 발생시켜 초음파 발사

            trig = 1;

            wait_us(10);

            trig = 0;



            // Echo 신호의 HIGH 유지 시간을 측정

            Timer echo_timer;

            while(echo == 0); 

            echo_timer.start();

            while(echo == 1); 

            echo_timer.stop();



            // 측정된 시간을 cm 단위 거리로 환산

            float distance = echo_timer.read_us() / 58.0f;



            // 사람이 제한거리(30cm 이내)로 접근하면 경고음 플래그 ON 

            if (distance < 30.0f && distance > 0.0f) {

                distance_alarm = true; 

            } else {

                distance_alarm = false; 

                buzzer = 0; // 구역을 벗어나면 부저 즉시 정지

            }

        }



        // 접근 경보 상황일 때 다른 루틴을 블로킹하지 않고 경고음 주파수 출력 

        if (distance_alarm) {

            if (current_time - last_buzzer_time >= 2) { // 2ms 주기로 핀을 흔들어 경고음 발생 

                last_buzzer_time = current_time;

                buzzer = !buzzer; 

            }

        }



        // =========================================================================

        // 기능 2: 움직임 감지 시 경고등 시스템 (PIR 센서 및 빨간색 LED)

        // =========================================================================

        // PIR 센서가 물체의 움직임을 포착(1)하면 빨간색 경고등을 깜박임 

        if (pir == 1) {

            if (current_time - last_red_led_time >= 250) { // 250ms 간격으로 비블로킹 토글 

                last_red_led_time = current_time;

                red_led = !red_led;

            }

        } else {

            red_led = 0; // 움직임이 없으면 경고등 소등

        }



        // =========================================================================

        // 기능 3: 밤에는 자동 조명 시스템 (조도 센서에 따른 초록색 LED PWM 제어)

        // =========================================================================

        // CDS 센서로부터 아날로그 값(0.0 ~ 1.0)을 읽어옴

        float light_val = cds.read();

        

        // 요구사항 반영: 밤(어두울수록)이 되면 켜지도록 논리 반전 매핑 [cite: 2, 3]

        float pwm_val = 1.0f - light_val;

        

        // 완전히 밝은 낮 환경(조도 값 0.7 이상)에서는 방범등 자동 완전 소등 [cite: 2, 3]

        if (light_val > 0.7f) {

            pwm_val = 0.0f;

        }

        

        // 초록색 야간 방범등에 PWM 밝기 값 최종 반영 

        green_led = pwm_val;



        // =========================================================================

        // 기능 4: 버튼으로 수동 조명 제어 시스템 (외부 버튼 및 파란색 LED)

        // =========================================================================

        // 풀업 스위치이므로 버튼이 눌리면 신호가 0(LOW)으로 떨어짐 

        if (button == 0) {

            // 접점 불량으로 조명이 연속 난사되는 현상을 300ms 디바운싱 타이머로 차단

            if (current_time - last_button_time >= 300) {

                last_button_time = current_time;

                blue_led = !blue_led; // 수동 방범등 상태 반전 (ON/OFF) 

            }

        }

    }

}