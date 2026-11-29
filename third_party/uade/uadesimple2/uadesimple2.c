#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <ao/ao.h>
#include <stdlib.h>
#include <stdio.h>
#include <netinet/in.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include <sysincludes.h>
#include <assert.h>
#include <errno.h>
#include <dirent.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "songinfo.h"
#include "uadecontrol.h"
#include "uadeconstants.h"
#include "ossupport.h"
#include "uadeconfig.h"
#include "uadeconf.h"
#include "sysincludes.h"
#include "songdb.h"
#include "uadestate.h"
#include "amigafilter.h"

// No Debug Messages
// #define printf(...)


int uade_song_end_trigger;

static ao_device *libao_device = NULL;

void audio_close(void) {
  if (libao_device) {
    /* Work-around libao/alsa, sleep 10ms to drain audio stream. */
    usleep(10000);
    ao_close(libao_device);
  }
}

/* buffer_time is given in milliseconds */
int audio_init(int frequency, int buffer_time) {
  int driver;
  ao_sample_format format;
  ao_initialize();
  format.bits = UADE_BYTES_PER_SAMPLE * 8;
  format.channels = UADE_CHANNELS;
  format.rate = frequency;
  format.byte_format = AO_FMT_NATIVE;
  format.matrix=NULL;

  printf ("AlsaInit: %dBit %dChannel %dFreq %dByteFormat.\n",format.bits,format.channels, format.rate ,format.byte_format);

  driver = ao_default_driver_id();
  libao_device = ao_open_live(driver, &format, NULL);
  if (libao_device == NULL) {
	  printf("Error opening device: errno %d\n", errno);
    return (0);
  }
  return 1;
}
 

int audio_play(unsigned char *samples, int bytes) {
  /* ao_play returns 0 on failure */
  return ao_play(libao_device, (char *) samples, bytes);
}

static void cleanup(void) {
    audio_close();
}


int play_loop(struct uade_state *state) {

  uint16_t *sm;
  int i;
  uint32_t *u32ptr;
  uint8_t space[UADE_MAX_MESSAGE_SIZE];
  struct uade_msg *um = (struct uade_msg *) space;
  uint8_t sampledata[UADE_MAX_MESSAGE_SIZE];
  int left = 0;
  int what_was_left = 0;
  int subsong_end = 0;
  int next_song = 0;
  int ret;
  int tailbytes = 0;
  int playbytes;
  char *reason;
  int64_t subsong_bytes = 0;
  const int framesize = UADE_BYTES_PER_SAMPLE * UADE_CHANNELS;
  const int bytes_per_second = UADE_BYTES_PER_FRAME * state->config.frequency;
  enum uade_control_state controlstate = UADE_S_STATE;

  struct uade_ipc *ipc = &state->ipc;
  struct uade_song *us = state->song;
  struct uade_effect *ue = &state->effects;
  struct uade_config *uc = &state->config;

  uade_effect_reset_internals();

  while (next_song == 0) {

    if (controlstate == UADE_S_STATE) {
      if (subsong_end && uade_song_end_trigger == 0) {
			if (uc->one_subsong == 0 && us->cur_subsong != -1 && us->max_subsong != -1) {
				us->cur_subsong++;
				if (us->cur_subsong > us->max_subsong) {
					uade_song_end_trigger = 1;
				} else {
					subsong_end = 0;
					subsong_bytes = 0;
					uade_change_subsong(state);
					printf("Changing to subsong %d from range [%d, %d]\n", us->cur_subsong, us->min_subsong, us->max_subsong);
				}
			} else 
				uade_song_end_trigger = 1;
      }

      if (uade_song_end_trigger) {
			next_song = 1;
			if (uade_send_short_message(UADE_COMMAND_REBOOT, ipc)) {
				printf("Can not send reboot\n");
				return 0;
			}
			goto sendtoken;
      }

      left = uade_read_request(ipc);

		sendtoken:
      if (uade_send_short_message(UADE_COMMAND_TOKEN, ipc)) {
			printf("Can not send token\n");
			return 0;
      }

      controlstate = UADE_R_STATE;

      if (what_was_left) {
			if (subsong_end) {
				// We can only rely on 'tailbytes' amount which was determined earlier when UADE_REPLY_SONG_END happened 
				playbytes = tailbytes;
				tailbytes = 0;
			} else 
				playbytes = what_was_left;
				
			us->out_bytes += playbytes;
			subsong_bytes += playbytes;
			uade_effect_run(ue, (int16_t *) sampledata, playbytes / framesize);

			if (!audio_play(sampledata, playbytes)) {
				printf("libao error detected.\n");
				return 0;
			}

			// FIX ME 
			if (uc->timeout != -1 && uc->use_timeouts) {
				if (uade_song_end_trigger == 0) {
					if (us->out_bytes / bytes_per_second >= uc->timeout) {
						printf("Song end (timeout %ds)\n", uc->timeout);
						uade_song_end_trigger = 1;
					}
				}
			}

			if (uc->subsong_timeout != -1 && uc->use_timeouts) {
				if (subsong_end == 0 && uade_song_end_trigger == 0) {
					if (subsong_bytes / bytes_per_second >= uc->subsong_timeout) {
						printf("Song end (subsong timeout %ds)\n", uc->subsong_timeout);
						subsong_end = 1;
					}
				}
			}
      }
	
    } else {

      /* receive state */
      if (uade_receive_message(um, sizeof(space), ipc) <= 0) {
			printf("Can not receive events from uade\n");
			return 0;
      }
      
      switch (um->msgtype) {

      case UADE_COMMAND_TOKEN: 
			controlstate = UADE_S_STATE; 
		break;

      case UADE_REPLY_DATA: 
			sm = (uint16_t *) um->data; 
			for (i = 0; i < um->size; i += 2) { *sm = ntohs(*sm); sm++; }
			assert (left == um->size);
			assert (sizeof sampledata >= um->size);
			memcpy(sampledata, um->data, um->size);
			what_was_left = left;
			left = 0;
		break;
	
      case UADE_REPLY_FORMATNAME:
			uade_check_fix_string(um, 128);
			printf("Format name: %s\n", (uint8_t *) um->data);
		break;
	
      case UADE_REPLY_MODULENAME:
			uade_check_fix_string(um, 128);
			printf("Module name: %s\n", (uint8_t *) um->data);
		break;

      case UADE_REPLY_MSG:
			uade_check_fix_string(um, 128);
			printf("Message: %s\n", (char *) um->data);
		break;

      case UADE_REPLY_PLAYERNAME:
			uade_check_fix_string(um, 128);
			printf("Player name: %s\n", (uint8_t *) um->data);
		break;

      case UADE_REPLY_SONG_END:
			if (um->size < 9) {
				printf("Invalid song end reply\n");
				exit(-1);
			}
			tailbytes = ntohl(((uint32_t *) um->data)[0]);
			// next ntohl() is only there for a principle. it is not useful 
			if (ntohl(((uint32_t *) um->data)[1]) == 0) {
				// normal happy song end. go to next subsong if any 
				subsong_end = 1;
			} else {
				// unhappy song end (error in the 68k side). skip to next song ignoring possible subsongs 
				uade_song_end_trigger = 1;
			}
			i = 0;
			reason = (char *) &um->data[8];
			while (reason[i] && i < (um->size - 8)) i++;
			if (reason[i] != 0 || (i != (um->size - 9))) {
				printf("broken reason string with song end notice\n");
				exit(-1);
			}
			printf("Song end (%s)\n", reason);
		break;

      case UADE_REPLY_SUBSONG_INFO:
			if (um->size != 12) {
				printf("subsong info: too short a message\n");
				exit(-1);
			}

			u32ptr = (uint32_t *) um->data;
			us->min_subsong = ntohl(u32ptr[0]);
			us->max_subsong = ntohl(u32ptr[1]);
			us->cur_subsong = ntohl(u32ptr[2]);

			printf("subsong: %d from range [%d, %d]\n", us->cur_subsong, us->min_subsong, us->max_subsong);

			if (!(-1 <= us->min_subsong && us->min_subsong <= us->cur_subsong && us->cur_subsong <= us->max_subsong)) {
				int tempmin = us->min_subsong, tempmax = us->max_subsong;
				printf("The player is broken. Subsong info does not match.\n");
				us->min_subsong = tempmin <= tempmax ? tempmin : tempmax;
				us->max_subsong = tempmax >= tempmin ? tempmax : tempmin;
				if (us->cur_subsong > us->max_subsong)
					us->max_subsong = us->cur_subsong;
				else if (us->cur_subsong < us->min_subsong)
				us->min_subsong = us->cur_subsong;
			}

			if ((us->max_subsong - us->min_subsong) != 0)
				printf("There are %d subsongs in range [%d, %d].\n", 1 + us->max_subsong - us->min_subsong, us->min_subsong, us->max_subsong);
		break;
	
      default:
			printf("Expected sound data. got %u.\n", (unsigned int) um->msgtype);
			return 0;
      }
    }
  }

  do {
    ret = uade_receive_message(um, sizeof(space), ipc);
    if (ret < 0) {
      printf("Can not receive events (TOKEN) from uade.\n");
      return 0;
    }
    if (ret == 0) {
      printf("End of input after reboot.\n");
      return 0;
    }
  } while (um->msgtype != UADE_COMMAND_TOKEN);

  printf("\n");
  return 0;
}


int main(int argc, char *argv[]) {
	
	char uadename[PATH_MAX];
   char configname[PATH_MAX];
   char playername[PATH_MAX];
   char scorename[PATH_MAX];
	char uadeconfname[PATH_MAX];
	char modulename[PATH_MAX];
	char songname[PATH_MAX];
	struct uade_state state;
	
	memset(&state, 0, sizeof state);
	
	if (argc <2) return (-1);
	
	if (uade_load_initial_config(uadeconfname, sizeof uadeconfname, &state.config, NULL) == 0) return (-1);
	
	snprintf(configname, sizeof configname, "%s/uaerc",state.config.basedir.name);
	snprintf(scorename, sizeof scorename, "%s/score",state.config.basedir.name);
	strlcpy(uadename, UADE_CONFIG_UADE_CORE, sizeof uadename);
	
	uade_spawn(&state, uadename, configname);
	//state.config.frequency = 44100;
   if (!audio_init(state.config.frequency, state.config.buffer_time)) return (-1);

	strlcpy(modulename, argv[1], sizeof modulename);
	state.song = NULL;
	state.ep = NULL;
	
	if (!uade_is_our_file(modulename, 0, &state)) { printf("Unknown format: %s\n", modulename); return (-1); }
	printf("Player: %s \n", state.ep->playername);
	
   if (strcmp(state.ep->playername, "custom") == 0) { strlcpy(playername, modulename, sizeof playername);
	    modulename[0] = 0;
	} else 
	  snprintf(playername, sizeof playername, "%s/players/%s", state.config.basedir.name, state.ep->playername);
	
	if (strlen(playername) == 0) return (-1);
	printf ("Player: %s\n",playername);

	// If no modulename given, try the playername as it can be a custom song 
	strlcpy(songname, modulename[0] ? modulename : playername, sizeof songname);

	if (!uade_alloc_song(&state, songname)) return (-1);

	if (state.ep != NULL) uade_set_ep_attributes(&state);

	// Now we have the final configuration in "uc". 
	uade_set_effects(&state);
	
	int ret = uade_song_initialization(scorename, playername, modulename, &state);
	
	if (ret == UADECORE_INIT_ERROR) { uade_unalloc_song(&state); return(-1); }
	if (ret == UADECORE_CANT_PLAY)  { uade_unalloc_song(&state); return(-1); }
	if (ret)  { printf("Unknown error from uade_song_initialization()\n"); return(-1); }
	  
	play_loop(&state);

	uade_unalloc_song(&state);
   cleanup();
	
	return (0);
}


