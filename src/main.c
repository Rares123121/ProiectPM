#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdlib.h>
#include <util/delay.h>
#include <string.h>

// variabile pt timer si buton
volatile uint32_t milisecunde_trecute = 0;
volatile uint8_t buton_apasat = 0;

// functii folosite pentru a opri/porni buzzerul
void buzzer_pornit() {
    TCCR2A |= (1 << COM2B1); 
}

void buzzer_oprit() {
    TCCR2A &= ~(1 << COM2B1); 
    PORTD &= ~(1 << PD3);     
}

ISR(TIMER0_COMPA_vect) {
    milisecunde_trecute++; 
}

uint32_t millis() {
    uint32_t timp_curent;
    cli(); 
    timp_curent = milisecunde_trecute;
    sei(); 
    return timp_curent;
}

ISR(INT0_vect) {
    buton_apasat = 1; 
}


void setup() {
    // LED-uri
    DDRB |= (1 << PB0) | (1 << PB1) | (1 << PB2) | (1 << PB4);
    PORTB &= ~((1 << PB0) | (1 << PB1) | (1 << PB2) | (1 << PB4));

    // buton
    DDRD &= ~(1 << PD2); 
    PORTD |= (1 << PD2); 
    
    // buzzer
    DDRD |= (1 << PD3);   
    PORTD &= ~(1 << PD3); 

    // timer0 pt crono,etru
    TCCR0A |= (1 << WGM01); 
    TCCR0B |= (1 << CS01) | (1 << CS00); 
    OCR0A = 249; 
    TIMSK0 |= (1 << OCIE0A);

    // timer2 pt buzzer
    TCCR2A |= (1 << WGM21) | (1 << WGM20); 
    TCCR2B |= (1 << WGM22);  
    TCCR2B |= (1 << CS22) | (1 << CS21);
    OCR2A = 141; 
    OCR2B = 0; 

    EICRA |= (1 << ISC01);
    EICRA &= ~(1 << ISC00);
    EIMSK |= (1 << INT0);

    sei();
}

// generez sunete pe buzzer 
void play_note(uint16_t frecventa, uint8_t volum_procent) {
    if (frecventa == 0 || volum_procent == 0) {
        buzzer_oprit();
        return;
    }
    if (volum_procent > 90)
        volum_procent = 90;
    uint32_t valoare_ocr2a = (62500UL / frecventa) - 1;
    if (valoare_ocr2a > 255) 
        valoare_ocr2a = 255;
    
    OCR2A = (uint8_t)valoare_ocr2a;
    OCR2B = (uint8_t)((valoare_ocr2a * volum_procent) / 100);
    buzzer_pornit();
}

// folosind anunmite frecvente generez un sunet de timp bun
void sunetTimpBun() {
    play_note(1319, 90); _delay_ms(120); 
    play_note(1568, 90); _delay_ms(120); 
    play_note(2637, 90); _delay_ms(120); 
    play_note(2093, 90); _delay_ms(120); 
    play_note(2349, 90); _delay_ms(120); 
    play_note(3136, 90); _delay_ms(120);
    buzzer_oprit();
}

// la fel si aici dar pentru sunet de timp mai slab
void sunetTimpRau() {
    play_note(300, 90); 
    _delay_ms(300);             
    buzzer_oprit(); _delay_ms(30); 
    play_note(250, 90); 
    _delay_ms(300);             
    buzzer_oprit(); _delay_ms(30);
    play_note(200, 90); 
    _delay_ms(600);             
    buzzer_oprit();
}

int main(void) {
    USART0_init(9600);
    setup();

    uint8_t debounce_activ = 0;
    uint32_t timp_start_debounce = 0;
    uint8_t pini_led[] = {PB0, PB1, PB2, PB4};
    uint8_t index_led = 0;                     
    uint32_t timp_ultima_schimbare = 0;
    uint8_t joc_pornit = 0;
    uint32_t interval_curent = 1000;
    uint32_t timp_start_reactie = 0;    
    
    USART0_print("Conectat la Bluetooth\n");
    char buf[20];
    uint32_t idx = 0;

    while (1) {
        uint32_t timp_acum = millis();

        // citesc ceea ce primesc de pe aplicatia mobila
        if((UCSR0A & (1 << RXC0))){
            char c = USART0_receive();
            if(c == '\n' || c == '\r'){
                buf[idx] = '\0';
                idx = 0;
                // daca primesc start incep jocul
                if(strcmp(buf, "START") == 0){
                    if (joc_pornit == 0) {
                        USART0_print("PREGATIRE\n");
                        srand(timp_acum);
                        joc_pornit = 1;                 
                        index_led = 0;                  
                        timp_ultima_schimbare = timp_acum; 
                    }
                }
            } else {
                buf[idx++] = c;
            }
        }

        // daca am pornit jocul, adica satrea 1, ledurile incep sa se apinda succesiv
        // la fiecare aprindere generandu-se si un semnal sonor
        if (joc_pornit == 1) {
            if (timp_acum - timp_ultima_schimbare >= interval_curent) {
                if (index_led < 4) {
                    PORTB |= (1 << pini_led[index_led]); 
                    play_note(250, 90);
                    _delay_ms(50);
                    buzzer_oprit();

                    index_led++;
                    if (index_led == 4) { // daca am ajuns la ledul 4 geenrez un timp random in care sa se stinga
                        interval_curent = 1000 + (rand() % 3001); 
                    } else {
                        interval_curent = 1000; 
                    }
                } else {
                    // daca toate ledurile sunt pornite, le sting
                    PORTB &= ~((1 << PB0) | (1 << PB1) | (1 << PB2) | (1 << PB4));
                    USART0_print("START\n");
                    //play_note(1000, 50); 
                    joc_pornit = 2; 
                    timp_start_reactie = timp_acum;
                }
                timp_ultima_schimbare = timp_acum;
            }
        }

        if (buton_apasat) {
            buton_apasat = 0;          
            debounce_activ = 1;        
            timp_start_debounce = timp_acum; 
        }

        // logica pentru debounce
        if (debounce_activ && (timp_acum - timp_start_debounce >= 40)) {
            if (!(PIND & (1 << PD2))) {
               if (joc_pornit == 0) {
                    USART0_print("PREGATIRE\n");
                    srand(timp_acum);
                    joc_pornit = 1;                 
                    index_led = 0;                  
                    timp_ultima_schimbare = timp_acum; 
                } else if (joc_pornit == 1) {
                    USART0_print("Ai apasat inainte de start\n");
                    // sting toate ledurile in acest caz
                    PORTB &= ~((1 << PB0) | (1 << PB1) | (1 << PB2) | (1 << PB4)); 
                    play_note(150, 90);
                    _delay_ms(500); 
                    buzzer_oprit();
                    joc_pornit = 0; 
                } else if (joc_pornit == 2) {
                    buzzer_oprit(); 
                    uint32_t timp_reactie = timp_acum - timp_start_reactie;
                    
                    USART0_print("Timp de reactie: ");
                    USART0_print_u32(timp_reactie);
                    USART0_print(" ms\n\n"); 
                    
                    if (timp_reactie < 300) {
                        //sunet_mario();
                        sunetTimpBun();
                        _delay_ms(1000);
                    } else if (timp_reactie > 350) {
                        sunetTimpRau();
                        _delay_ms(1000);
                    } else {
                        play_note(600, 90);
                        _delay_ms(500);
                        buzzer_oprit();
                    }
                    joc_pornit = 0; 
                }
            }
            debounce_activ = 0; 
        }
    }
}