// ###########################################################
// ### Author : Pascal Roobrouck aka. Strooom              ###
// ### License CC BY-NC-SA 4.0                             ###
// ###########################################################

class  pt6302 {

#ifndef unitTesting
    private:
#endif

enum class command {
    dcram_data_write = 0,
    crram_data_write = 1,
    adram_data_write = 2,
    general_output_port_set = 3,
    display_duty_set = 4,
    nmbr_of_digits_set = 5,
    all_lights_off = 6

};

};